#include "test.h"
#include "context.h"
#include <assert.h>
#include <stdlib.h>
#include <string.h>

TEST(search, fdr)
{
}

/** Returns the cost of PLAN, which must be a plain integer */
static int planCost(const pddl_plan_op_ids_t *plan)
{
    assert(pddlNumIsPlainInt(&plan->cost) && plan->cost.delta == 0);
    return plan->cost.val.i;
}

/** Extracts the plan of the latest goal of SEARCH both as operator IDs and
 *  as operator names, asserts that both are the same plan and that it is
 *  valid, and returns it in PLAN (initialized here) */
static void extractPlan(pddl_search_t *search,
                        const pddl_fdr_t *fdr,
                        pddl_plan_op_ids_t *plan)
{
    pddlPlanOpIDsInit(plan);
    int ret = pddlSearchExtractPlanOpIDs(search, plan, &C.err);
    assert(ret == 0);

    pddl_plan_op_names_t names;
    pddlPlanOpNamesInit(&names);
    ret = pddlSearchExtractPlanOpNames(search, &names, &C.err);
    assert(ret == 0);
    assert(names.op_size == pddlIVecSize(&plan->op));
    for (int i = 0; i < names.op_size; ++i){
        int op_id = pddlIVecGet(&plan->op, i);
        assert(strcmp(names.op[i], fdr->op.op[op_id]->name) == 0);
    }
    assert(pddlNumExactEq(&names.cost, &plan->cost));

    int val = validatePlanOpNames(&names);
    assert(val == 0);
    pddlPlanOpNamesFree(&names);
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
        pddl_plan_op_ids_t plan;
        extractPlan(search, &C.fdr, &plan);
        printf("Cost: %d\n", planCost(&plan));
        fflush(stdout);
        if (C.optimal_cost >= 0)
            assert(planCost(&plan) == C.optimal_cost);
        pddlPlanOpIDsFree(&plan);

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
        pddl_plan_op_ids_t plan;
        extractPlan(search, &C.fdr, &plan);
        if (C.optimal_cost >= 0)
            assert(planCost(&plan) >= C.optimal_cost);
        pddlPlanOpIDsFree(&plan);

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
    cfg.fdr.task = &C.fdr;
    cfg.alg = search;
    cfg.fdr.heur = heur;
    cfg.h_weight = h_weight;
    cfg.fdr.succ_gen_tree_order = succ_gen_tree_order;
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
    _search(pddlHeurHMax(&C.fdr, NULL, &C.err), PDDL_SEARCH_ASTAR, 1);
}

TEST(search_astar_lmc, search)
{
    _search(pddlHeurLMCut(&C.fdr, NULL, &C.err), PDDL_SEARCH_ASTAR, 1);
}

TEST(search_gbfs_ff, search)
{
    _search(pddlHeurHFF(&C.fdr, NULL, &C.err), PDDL_SEARCH_GBFS, 1);
}

TEST(search_lazy_ff, search)
{
    _search(pddlHeurHFF(&C.fdr, NULL, &C.err), PDDL_SEARCH_LAZY, 1);
}

TEST(search_gbfs_add, search)
{
    _search(pddlHeurHAdd(&C.fdr, NULL, &C.err), PDDL_SEARCH_GBFS, 1);
}

TEST(search_lazy_add, search)
{
    _search(pddlHeurHAdd(&C.fdr, NULL, &C.err), PDDL_SEARCH_LAZY, 1);
}

TEST(search_wastar_ff, search)
{
    _search(pddlHeurHFF(&C.fdr, NULL, &C.err), PDDL_SEARCH_WEIGHTED_ASTAR, 2);
}

/*
 * A* with LM-cut generating successors in the order of the successor
 * generator still finds an optimal plan.
 */
TEST(search_astar_lmc_succ_gen_tree_order, search)
{
    _searchCfg(pddlHeurLMCut(&C.fdr, NULL, &C.err), PDDL_SEARCH_ASTAR, 1,
               pddl_true);
}

/*
 * GBFS with hFF generating successors in the order of the successor
 * generator finds a valid plan.
 */
TEST(search_gbfs_ff_succ_gen_tree_order, search)
{
    _searchCfg(pddlHeurHFF(&C.fdr, NULL, &C.err), PDDL_SEARCH_GBFS, 1,
               pddl_true);
}

/* Constructor of the main heuristic of one search. Heuristics may cache
 * h-values by state IDs, which identify states only within one search, so
 * every search gets its own heuristic (see pddlHeurEstimate()). */
typedef pddl_heur_t *(*heur_new_fn)(void);

static pddl_heur_t *heurNewBlind(void)
{
    return pddlHeurBlind();
}

static pddl_heur_t *heurNewLMCut(void)
{
    pddl_heur_t *heur = pddlHeurLMCut(&C.fdr, NULL, &C.err);
    assert(heur != NULL);
    return heur;
}

static pddl_heur_t *heurNewHFF(void)
{
    pddl_heur_t *heur = pddlHeurHFF(&C.fdr, NULL, &C.err);
    assert(heur != NULL);
    return heur;
}

/* Creates the search configured by CFG with the main heuristic created by
 * NEW_HEUR (CFG->heur is ignored), which is stored in *HEUR and must be
 * deleted after the search. */
static pddl_search_t *searchNewHeur(const pddl_search_config_t *cfg,
                                    heur_new_fn new_heur,
                                    pddl_heur_t **heur)
{
    pddl_search_config_t cfg_heur = *cfg;
    *heur = new_heur();
    cfg_heur.fdr.heur = *heur;
    pddl_search_t *search = pddlSearchNew(&cfg_heur, &C.err);
    assert(search != NULL);
    return search;
}

/* Runs the search configured by CFG with the heuristic created by NEW_HEUR
 * to the end; it fills STAT with its statistics and returns the cost of the
 * found (and validated) plan, or -1 if the task is unsolvable. */
static int runSearch(const pddl_search_config_t *cfg,
                     heur_new_fn new_heur,
                     pddl_search_stat_t *stat)
{
    pddl_heur_t *heur;
    pddl_search_t *search = searchNewHeur(cfg, new_heur, &heur);
    int ret = pddlSearchInitStep(search, &C.err);
    assert(ret != PDDL_SEARCH_ERR);
    while (ret == PDDL_SEARCH_CONT)
        ret = pddlSearchStep(search, &C.err);
    pddlSearchStat(search, stat);

    int cost = -1;
    if (ret == PDDL_SEARCH_FOUND){
        pddl_plan_op_ids_t plan;
        extractPlan(search, &C.fdr, &plan);
        cost = planCost(&plan);
        pddlPlanOpIDsFree(&plan);
    }else{
        assert(ret == PDDL_SEARCH_EXHAUSTED);
    }
    pddlSearchDel(search);
    pddlHeurDel(heur);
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
    pddl_search_config_t cfg = PDDL_SEARCH_CONFIG_INIT;
    cfg.fdr.task = &C.fdr;
    cfg.alg = PDDL_SEARCH_ASTAR;
    assert(cfg.fdr.state_pool.packer_cfg.layout
                == PDDL_FDR_STATE_PACKER_LAYOUT_FFD);
    pddl_search_stat_t stat_ffd;
    int cost_ffd = runSearch(&cfg, heurNewLMCut, &stat_ffd);

    cfg.fdr.state_pool.packer_cfg.layout = layout;
    cfg.fdr.state_pool.packer_cfg.ilp_time_limit = time_limit;
    pddl_search_stat_t stat;
    int cost = runSearch(&cfg, heurNewLMCut, &stat);

    assert(cost_ffd == cost);
    if (C.optimal_cost >= 0)
        assert(cost == C.optimal_cost);
    assert(stat_ffd.expanded == stat.expanded);
    assert(stat_ffd.evaluated == stat.evaluated);
    assert(stat_ffd.generated == stat.generated);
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
 * Asserts that A* with the heuristic created by NEW_HEUR (for each search)
 * behaves the same with the state
 * pool of the type TYPE (the tree used for all states, the check of
 * tree-or-ffd-array at CHECK_STATES states with the minimum ratio
 * MIN_RATIO, and the incremental insertion of states if INCREMENTAL_INSERT
 * is true) as with the default array of the state pool: the same plan cost
 * and the same numbers of expanded, evaluated, and generated states (state
 * IDs do not depend on the representation of the pool).
 */
static void searchAStarPool(heur_new_fn new_heur,
                            pddl_fdr_state_pool_type_t type,
                            int check_states,
                            float min_ratio,
                            pddl_bool_t incremental_insert)
{
    pddl_search_config_t cfg = PDDL_SEARCH_CONFIG_INIT;
    cfg.fdr.task = &C.fdr;
    cfg.alg = PDDL_SEARCH_ASTAR;
    assert(cfg.fdr.state_pool.type == PDDL_FDR_STATE_POOL_ARRAY);
    pddl_search_stat_t stat_array;
    int cost_array = runSearch(&cfg, new_heur, &stat_array);

    cfg.fdr.state_pool.type = type;
    cfg.fdr.state_pool.tree_min_state_size = 0;
    cfg.fdr.state_pool.fallback_to_ffd_array_check_states = check_states;
    cfg.fdr.state_pool.fallback_to_ffd_array_min_ratio = min_ratio;
    cfg.fdr.state_pool_incremental_insert = incremental_insert;
    pddl_search_stat_t stat;
    int cost = runSearch(&cfg, new_heur, &stat);

    assert(cost_array == cost);
    if (C.optimal_cost >= 0)
        assert(cost == C.optimal_cost);
    assert(stat_array.expanded == stat.expanded);
    assert(stat_array.evaluated == stat.evaluated);
    assert(stat_array.generated == stat.generated);
}

/*
 * Blind A* behaves the same with the tree representation of the state pool
 * as with the array (see searchAStarPool()).
 */
TEST(search_blind_pool_tree, search)
{
    searchAStarPool(heurNewBlind, PDDL_FDR_STATE_POOL_TREE, 1, 1.f,
                    pddl_false);
}

/*
 * A* with LM-cut behaves the same with the tree representation of the
 * state pool as with the array (see searchAStarPool()).
 */
TEST(search_astar_lmc_pool_tree, search)
{
    searchAStarPool(heurNewLMCut,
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
    searchAStarPool(heurNewBlind, PDDL_FDR_STATE_POOL_TREE_OR_FFD_ARRAY,
                    10, 1e9f, pddl_false);
    searchAStarPool(heurNewBlind, PDDL_FDR_STATE_POOL_TREE_OR_FFD_ARRAY,
                    10, 0.f, pddl_false);
}

/*
 * A* with LM-cut behaves the same with tree-or-ffd-array switching to the
 * array during the search as with the array (see
 * search_blind_pool_tree_or_ffd_array).
 */
TEST(search_astar_lmc_pool_tree_or_ffd_array, search)
{
    searchAStarPool(heurNewLMCut,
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
    searchAStarPool(heurNewBlind, PDDL_FDR_STATE_POOL_TREE, 1, 1.f,
                    pddl_true);
}

/*
 * A* with LM-cut behaves the same with the incremental insertion into the
 * tree representation of the state pool as with the array (see
 * searchAStarPool()).
 */
TEST(search_astar_lmc_pool_tree_incremental, search)
{
    searchAStarPool(heurNewLMCut,
                    PDDL_FDR_STATE_POOL_TREE, 1, 1.f, pddl_true);
}

/*
 * Blind A* behaves the same with the incremental insertion into
 * tree-or-ffd-array as with the array (see
 * search_blind_pool_tree_or_ffd_array).
 */
TEST(search_blind_pool_tree_or_ffd_array_incremental, search)
{
    searchAStarPool(heurNewBlind, PDDL_FDR_STATE_POOL_TREE_OR_FFD_ARRAY,
                    10, 1e9f, pddl_true);
    searchAStarPool(heurNewBlind, PDDL_FDR_STATE_POOL_TREE_OR_FFD_ARRAY,
                    10, 0.f, pddl_true);
}

/*
 * Asserts that the greedy search ALG with the heuristic created by NEW_HEUR
 * (for each search) never re-opens
 * closed states by default, and that with
 * pddl_search_config_t.greedy_reopen_closed_states it finds a valid plan
 * (no cheaper than the optimal one) iff the default configuration does.
 */
static void searchGreedyReopen(heur_new_fn new_heur, pddl_search_alg_t alg)
{
    pddl_search_config_t cfg = PDDL_SEARCH_CONFIG_INIT;
    cfg.fdr.task = &C.fdr;
    cfg.alg = alg;
    assert(!cfg.greedy_reopen_closed_states);
    pddl_search_stat_t stat;
    int cost = runSearch(&cfg, new_heur, &stat);
    assert(stat.reopen == 0);

    cfg.greedy_reopen_closed_states = pddl_true;
    pddl_search_stat_t stat_reopen;
    int cost_reopen = runSearch(&cfg, new_heur, &stat_reopen);

    assert((cost < 0) == (cost_reopen < 0));
    if (cost_reopen < 0){
        assert(C.optimal_cost < 0);
    }else if (C.optimal_cost >= 0){
        assert(cost_reopen >= C.optimal_cost);
    }
}

/*
 * GBFS with FF re-opens closed states only if configured to do so (see
 * searchGreedyReopen()).
 */
TEST(search_gbfs_ff_reopen, search)
{
    searchGreedyReopen(heurNewHFF, PDDL_SEARCH_GBFS);
}

/*
 * Lazy GBFS with FF re-opens closed states only if configured to do so (see
 * searchGreedyReopen()).
 */
TEST(search_lazy_ff_reopen, search)
{
    searchGreedyReopen(heurNewHFF, PDDL_SEARCH_LAZY);
}

/* Runs the search configured by CFG with the heuristic created by NEW_HEUR
 * to the end; it fills STAT with its statistics and returns the final
 * status. */
static pddl_search_status_t runSearchStatus(const pddl_search_config_t *cfg,
                                            heur_new_fn new_heur,
                                            pddl_search_stat_t *stat)
{
    pddl_heur_t *heur;
    pddl_search_t *search = searchNewHeur(cfg, new_heur, &heur);
    pddl_search_status_t ret = pddlSearchInitStep(search, &C.err);
    while (ret == PDDL_SEARCH_CONT)
        ret = pddlSearchStep(search, &C.err);
    pddlSearchStat(search, stat);
    pddlSearchDel(search);
    pddlHeurDel(heur);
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

/** Runs blind A* ALG on the task with saturating costs, see
 *  search_astar_saturated_cost */
static void astarSaturatedCost(pddl_search_alg_t alg)
{
    const int cost = INT_MAX / 2;
    pddl_fdr_t fdr;
    initFDRWithOpCost(&fdr, cost);

    pddl_search_config_t cfg = PDDL_SEARCH_CONFIG_INIT;
    cfg.fdr.task = &fdr;
    cfg.alg = alg;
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
            pddl_plan_op_ids_t plan;
            extractPlan(search, &fdr, &plan);
            int len = pddlIVecSize(&plan.op);
            assert(len <= 2);
            assert(planCost(&plan) == len * cost);
            pddlPlanOpIDsFree(&plan);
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
 * Blind A* on the task with all operator costs set to INT_MAX / 2: the
 * g-values of states up to the depth 2 fit into int, deeper states have
 * saturated g-values. A* either finds a plan of length at most 2, or it
 * fails with PDDL_SEARCH_ERR (with the error set) on the first popped state
 * with a saturated f-value.
 */
TEST(search_astar_saturated_cost, search)
{
    astarSaturatedCost(PDDL_SEARCH_ASTAR);
}

/*
 * Blind transition-based A* on the task with saturating costs: the same as
 * search_astar_saturated_cost, but it fails on the first popped transition
 * with a saturated f-value.
 */
TEST(search_trans_astar_saturated_cost, search)
{
    astarSaturatedCost(PDDL_SEARCH_TRANS_ASTAR);
}

/** Runs weighted A* ALG with the weight INT_MAX, see
 *  search_wastar_saturated_weight */
static void wastarSaturatedWeight(pddl_search_alg_t alg)
{
    pddl_heur_t *heur = pddlHeurLMCut(&C.fdr, NULL, &C.err);
    pddl_search_config_t cfg = PDDL_SEARCH_CONFIG_INIT;
    cfg.fdr.task = &C.fdr;
    cfg.alg = alg;
    cfg.fdr.heur = heur;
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
            pddl_plan_op_ids_t plan;
            extractPlan(search, &C.fdr, &plan);
            if (C.optimal_cost >= 0)
                assert(planCost(&plan) >= C.optimal_cost);
            pddlPlanOpIDsFree(&plan);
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
 * Weighted A* with LM-cut and the weight INT_MAX: f = g + w * h saturates
 * for almost every state, so the search either fails with PDDL_SEARCH_ERR
 * (with the error set) and a saturated last f-value, or it ends regularly
 * (with a valid plan if found).
 */
TEST(search_wastar_saturated_weight, search)
{
    wastarSaturatedWeight(PDDL_SEARCH_WEIGHTED_ASTAR);
}

/*
 * Transition-based weighted A* with LM-cut and the weight INT_MAX: the
 * same as search_wastar_saturated_weight.
 */
TEST(search_trans_wastar_saturated_weight, search)
{
    wastarSaturatedWeight(PDDL_SEARCH_TRANS_WEIGHTED_ASTAR);
}

/*
 * GBFS (guided by FF computed on the original task) on the task with all
 * operator costs set to INT_MAX / 2: the saturated g-values do not affect
 * the greedy search, which never fails and finds a plan iff it finds one
 * on the original task.
 */
TEST(search_gbfs_saturated_cost, search)
{
    pddl_search_config_t cfg = PDDL_SEARCH_CONFIG_INIT;
    cfg.fdr.task = &C.fdr;
    cfg.alg = PDDL_SEARCH_GBFS;
    pddl_search_stat_t stat;
    int orig_cost = runSearch(&cfg, heurNewHFF, &stat);

    pddl_fdr_t fdr;
    initFDRWithOpCost(&fdr, INT_MAX / 2);
    cfg.fdr.task = &fdr;
    pddl_search_status_t ret = runSearchStatus(&cfg, heurNewHFF, &stat);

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
}

/* Runs the search configured by CFG with the heuristic created by NEW_HEUR
 * to the end; it fills STAT with its statistics, sets *COST to the cost of
 * the found (and validated) plan, or to -1 if no plan was found, and
 * returns the final status. */
static pddl_search_status_t runSearchPlan(const pddl_search_config_t *cfg,
                                          heur_new_fn new_heur,
                                          pddl_search_stat_t *stat,
                                          int *cost)
{
    pddl_heur_t *heur;
    pddl_search_t *search = searchNewHeur(cfg, new_heur, &heur);
    pddl_search_status_t ret = pddlSearchInitStep(search, &C.err);
    while (ret == PDDL_SEARCH_CONT)
        ret = pddlSearchStep(search, &C.err);
    pddlSearchStat(search, stat);

    *cost = -1;
    if (ret == PDDL_SEARCH_FOUND){
        pddl_plan_op_ids_t plan;
        extractPlan(search, cfg->fdr.task, &plan);
        *cost = planCost(&plan);
        pddlPlanOpIDsFree(&plan);
    }
    pddlSearchDel(search);
    pddlHeurDel(heur);
    return ret;
}

/* Asserts that the search configured by CFG with the heuristic created by
 * NEW_HEUR does not find a plan within its upper bound on the plan cost. */
static void assertNoPlanWithinUpperBound(const pddl_search_config_t *cfg,
                                         heur_new_fn new_heur)
{
    pddl_search_stat_t stat;
    int cost;
    pddl_search_status_t ret = runSearchPlan(cfg, new_heur, &stat, &cost);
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

/** Runs A* ALG with LM-cut and an upper bound on the plan cost, see
 *  search_astar_upper_bound */
static void astarUpperBound(pddl_search_alg_t alg)
{
    pddl_search_config_t cfg = PDDL_SEARCH_CONFIG_INIT;
    cfg.fdr.task = &C.fdr;
    cfg.alg = alg;
    cfg.astar_stop_on_f_above_upper_bound = pddl_false;

    if (C.optimal_cost < 0){
        pddlNumSetInt(&cfg.plan_cost_upper_bound, 0);
        assertNoPlanWithinUpperBound(&cfg, heurNewLMCut);
        return;
    }

    pddlNumSetInt(&cfg.plan_cost_upper_bound, C.optimal_cost);
    pddl_search_stat_t stat;
    int cost;
    pddl_search_status_t ret = runSearchPlan(&cfg, heurNewLMCut, &stat,
                                             &cost);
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
    ret = runSearchPlan(&cfg, heurNewLMCut, &stat, &cost);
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
}

/*
 * A* with LM-cut and an upper bound on the plan cost (pruning by g-values
 * only): it finds an optimal plan if the bound is the optimal cost, and no
 * plan if the bound is the strict bound given as optimal - eps.
 */
TEST(search_astar_upper_bound, search)
{
    astarUpperBound(PDDL_SEARCH_ASTAR);
}

/*
 * Transition-based A* with LM-cut and an upper bound on the plan cost: the
 * same as search_astar_upper_bound.
 */
TEST(search_trans_astar_upper_bound, search)
{
    astarUpperBound(PDDL_SEARCH_TRANS_ASTAR);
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

    pddl_search_config_t cfg = PDDL_SEARCH_CONFIG_INIT;
    cfg.fdr.task = &C.fdr;
    cfg.alg = PDDL_SEARCH_GBFS;
    cfg.greedy_reopen_closed_states = pddl_true;
    pddlNumSetInt(&cfg.plan_cost_upper_bound, C.optimal_cost);

    pddl_search_stat_t stat;
    int cost;
    pddl_search_status_t ret = runSearchPlan(&cfg, heurNewHFF, &stat, &cost);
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
    ret = runSearchPlan(&cfg, heurNewHFF, &stat, &cost);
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
}

/** Runs the search ALG with a negative upper bound on the plan cost, see
 *  search_upper_bound_negative */
static void upperBoundNegative(pddl_search_alg_t alg)
{
    pddl_search_config_t cfg = PDDL_SEARCH_CONFIG_INIT;
    cfg.fdr.task = &C.fdr;
    cfg.alg = alg;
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
 * A negative upper bound on the plan cost prunes the initial state, so the
 * search terminates already in pddlSearchInitStep().
 */
TEST(search_upper_bound_negative, search)
{
    upperBoundNegative(PDDL_SEARCH_ASTAR);
}

/*
 * A negative upper bound on the plan cost prunes the initial state also in
 * all transition-based searches.
 */
TEST(search_trans_upper_bound_negative, search)
{
    upperBoundNegative(PDDL_SEARCH_TRANS_LAZY);
    upperBoundNegative(PDDL_SEARCH_TRANS_GBFS);
    upperBoundNegative(PDDL_SEARCH_TRANS_ASTAR);
    upperBoundNegative(PDDL_SEARCH_TRANS_WEIGHTED_ASTAR);
}

/** Runs A* ALG with LM-cut stopping on f-values above the upper bound,
 *  see search_astar_upper_bound_f_stop */
static void astarUpperBoundFStop(pddl_search_alg_t alg)
{
    if (C.optimal_cost < 0)
        return;

    pddl_search_config_t cfg = PDDL_SEARCH_CONFIG_INIT;
    cfg.fdr.task = &C.fdr;
    cfg.alg = alg;
    assert(cfg.astar_stop_on_f_above_upper_bound);
    pddlNumSetInt(&cfg.plan_cost_upper_bound, C.optimal_cost);

    pddl_search_stat_t stat_stop;
    int cost_stop;
    pddl_search_status_t ret = runSearchPlan(&cfg, heurNewLMCut, &stat_stop,
                                             &cost_stop);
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
    ret = runSearchPlan(&cfg, heurNewLMCut, &stat, &cost);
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
    ret = runSearchPlan(&cfg, heurNewLMCut, &stat, &cost);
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
}

/*
 * A* with LM-cut stopping on f-values above the upper bound on the plan
 * cost: with the optimal cost as the bound, it never stops before the goal,
 * so it finds an optimal plan expanding the same states as without the
 * stop; with the strict bound optimal - eps, it finds no plan.
 */
TEST(search_astar_upper_bound_f_stop, search)
{
    astarUpperBoundFStop(PDDL_SEARCH_ASTAR);
}

/*
 * Transition-based A* with LM-cut stopping on f-values (of the popped
 * transitions) above the upper bound on the plan cost: the same as
 * search_astar_upper_bound_f_stop.
 */
TEST(search_trans_astar_upper_bound_f_stop, search)
{
    astarUpperBoundFStop(PDDL_SEARCH_TRANS_ASTAR);
}

/** Runs weighted A* ALG with the optimal cost as the upper bound, see
 *  search_wastar_upper_bound_no_f_stop */
static void wastarUpperBoundNoFStop(pddl_search_alg_t alg)
{
    if (C.optimal_cost < 0)
        return;

    pddl_search_config_t cfg = PDDL_SEARCH_CONFIG_INIT;
    cfg.fdr.task = &C.fdr;
    cfg.alg = alg;
    cfg.h_weight = 2;
    assert(cfg.astar_stop_on_f_above_upper_bound);
    pddlNumSetInt(&cfg.plan_cost_upper_bound, C.optimal_cost);

    pddl_search_stat_t stat;
    int cost;
    pddl_search_status_t ret = runSearchPlan(&cfg, heurNewHFF, &stat, &cost);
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
}

/*
 * Weighted A* ignores pddl_search_config_t.astar_stop_on_f_above_upper_bound:
 * with the optimal cost as the bound, it finds an optimal plan even though
 * its f-values (g + w * h) may exceed the bound.
 */
TEST(search_wastar_upper_bound_no_f_stop, search)
{
    wastarUpperBoundNoFStop(PDDL_SEARCH_WEIGHTED_ASTAR);
}

/*
 * Transition-based weighted A* ignores
 * pddl_search_config_t.astar_stop_on_f_above_upper_bound: the same as
 * search_wastar_upper_bound_no_f_stop.
 */
TEST(search_trans_wastar_upper_bound_no_f_stop, search)
{
    wastarUpperBoundNoFStop(PDDL_SEARCH_TRANS_WEIGHTED_ASTAR);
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

        pddl_plan_op_ids_t plan;
        extractPlan(search, &C.fdr, &plan);
        assert(last_cost < 0 || planCost(&plan) < last_cost);
        last_cost = planCost(&plan);
        ++*num_plans;
        pddlPlanOpIDsFree(&plan);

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

    pddl_heur_t *heur = pddlHeurHFF(&C.fdr, NULL, &C.err);
    pddl_search_config_t cfg = PDDL_SEARCH_CONFIG_INIT;
    cfg.fdr.task = &C.fdr;
    cfg.alg = alg;
    cfg.fdr.heur = heur;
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

/** Runs anytime A* ALG with LM-cut, see search_anytime_astar_lmc */
static void anytimeAStarLMCut(pddl_search_alg_t alg)
{
    if (C.optimal_cost < 0)
        return;

    pddl_heur_t *heur = pddlHeurLMCut(&C.fdr, NULL, &C.err);
    pddl_search_config_t cfg = PDDL_SEARCH_CONFIG_INIT;
    cfg.fdr.task = &C.fdr;
    cfg.alg = alg;
    cfg.fdr.heur = heur;

    int num_plans;
    int cost = runAnytime(&cfg, &num_plans);
    assert(num_plans == 1);
    assert(cost == C.optimal_cost);
    pddlHeurDel(heur);
}

/*
 * Anytime A* with LM-cut finds exactly one plan, which is optimal, and then
 * ends with PDDL_SEARCH_EXHAUSTED (the f-values exceed the lowered bound).
 */
TEST(search_anytime_astar_lmc, search)
{
    anytimeAStarLMCut(PDDL_SEARCH_ASTAR);
}

/*
 * Anytime transition-based A* with LM-cut: the same as
 * search_anytime_astar_lmc.
 */
TEST(search_anytime_trans_astar_lmc, search)
{
    anytimeAStarLMCut(PDDL_SEARCH_TRANS_ASTAR);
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

    h = pddlHeurLMCut(&C.fdr, NULL, &C.err);
    assert(pddlHeurIsAdmissible(h));
    pddlHeurDel(h);

    h = pddlHeurHMax(&C.fdr, NULL, &C.err);
    assert(pddlHeurIsAdmissible(h));
    pddlHeurDel(h);

    h = pddlHeurHAdd(&C.fdr, NULL, &C.err);
    assert(!pddlHeurIsAdmissible(h));
    pddlHeurDel(h);

    h = pddlHeurHFF(&C.fdr, NULL, &C.err);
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

/** Runs blind A* on the tiny task, dumping the state space before and
 *  after the init step, after two steps, and at the end, and checks the
 *  found plan */
static void searchDumpTiny(void)
{
    pddl_fdr_t fdr;
    tinyTaskInit(&fdr, pddl_false);
    pddl_search_config_t cfg = PDDL_SEARCH_CONFIG_INIT;
    cfg.fdr.task = &fdr;
    cfg.alg = PDDL_SEARCH_ASTAR;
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

    pddl_plan_op_ids_t plan;
    pddlPlanOpIDsInit(&plan);
    int eret = pddlSearchExtractPlanOpIDs(search, &plan, &C.err);
    assert(eret == 0);
    assert(planCost(&plan) == 4);
    assert(pddlIVecSize(&plan.op) == 3);
    pddlPlanOpIDsFree(&plan);
    pddlSearchDel(search);
    pddlFDRFree(&fdr);
}

/*
 * pddlSearchWriteStateSpace() writes the expected state space of blind A*
 * on a tiny task before and after the init step, in the middle and at the
 * end of the search, and the search continues after each dump and finds an
 * optimal plan.
 */
TEST_ONCE(search_dump_tiny)
{
    searchDumpTiny();
}

/** Expected stored state of the tiny task: the node data and the state */
struct tiny_state {
    int parent;
    int g;
    pddl_bool_t closed;
    int x;
    int y;
};

/** Asserts that the stored states of SEARCH are exactly EXP[0..SIZE-1],
 *  read through pddlSearchNumStates(), pddlSearchGetNode() and
 *  pddlSearchGetFDRState() */
static void assertStates(pddl_search_t *search,
                         const struct tiny_state *exp,
                         int size)
{
    assert(pddlSearchNumStates(search) == (size_t)size);
    for (int id = 0; id < size; ++id){
        pddl_search_space_node_t node;
        int nret = pddlSearchGetNode(search, id, &node);
        assert(nret == 0);
        assert(node.id == (pddl_state_id_t)id);
        if (exp[id].parent < 0){
            assert(node.parent_id == PDDL_NO_STATE_ID);
        }else{
            assert(node.parent_id == (pddl_state_id_t)exp[id].parent);
        }
        assert(pddlNumIsPlainInt(&node.g_value));
        assert(node.g_value.val.i == exp[id].g);
        assert(node.is_closed == exp[id].closed);

        int state[2] = { -1, -1 };
        int ret = pddlSearchGetFDRState(search, id, state, &C.err);
        assert(ret == 0);
        assert(state[0] == exp[id].x);
        assert(state[1] == exp[id].y);
    }
}

/*
 * pddlSearchNumStates(), pddlSearchGetNode() and pddlSearchGetFDRState()
 * return the states stored by blind A* on the tiny task (the same states
 * as in search_dump_tiny) before and after the init step, in the middle
 * and at the end of the search, and reading them does not disturb the
 * search, which still finds an optimal plan.
 */
TEST_ONCE(search_states_tiny)
{
    pddl_fdr_t fdr;
    tinyTaskInit(&fdr, pddl_false);
    pddl_search_config_t cfg = PDDL_SEARCH_CONFIG_INIT;
    cfg.fdr.task = &fdr;
    cfg.alg = PDDL_SEARCH_ASTAR;
    pddl_search_t *search = pddlSearchNew(&cfg, &C.err);
    assert(search != NULL);

    assert(pddlSearchNumStates(search) == 0);
    pddl_search_status_t ret = pddlSearchInitStep(search, &C.err);
    assert(ret == PDDL_SEARCH_CONT);
    static const struct tiny_state exp_init[] = {
        { -1, 0, pddl_false, 0, 0 },
    };
    assertStates(search, exp_init, 1);

    for (int i = 0; i < 2; ++i){
        ret = pddlSearchStep(search, &C.err);
        assert(ret == PDDL_SEARCH_CONT);
    }
    static const struct tiny_state exp_mid[] = {
        { -1, 0, pddl_true, 0, 0 },
        { 0, 1, pddl_true, 1, 0 },
        { 0, 2, pddl_false, 0, 1 },
        { 1, 2, pddl_false, 2, 0 },
        { 1, 3, pddl_false, 1, 1 },
    };
    assertStates(search, exp_mid, 5);

    while (ret == PDDL_SEARCH_CONT)
        ret = pddlSearchStep(search, &C.err);
    assert(ret == PDDL_SEARCH_FOUND);
    static const struct tiny_state exp_end[] = {
        { -1, 0, pddl_true, 0, 0 },
        { 0, 1, pddl_true, 1, 0 },
        { 0, 2, pddl_true, 0, 1 },
        { 1, 2, pddl_true, 2, 0 },
        { 1, 3, pddl_true, 1, 1 },
        { 3, 4, pddl_true, 2, 1 },
    };
    assertStates(search, exp_end, 6);

    pddl_plan_op_ids_t plan;
    pddlPlanOpIDsInit(&plan);
    int eret = pddlSearchExtractPlanOpIDs(search, &plan, &C.err);
    assert(eret == 0);
    assert(planCost(&plan) == 4);
    pddlPlanOpIDsFree(&plan);
    pddlSearchDel(search);
    pddlFDRFree(&fdr);
}

/** Asserts that pddlSearchGetNode() fails on ID and leaves the node
 *  untouched */
static void assertGetNodeFails(const pddl_search_t *search,
                               pddl_state_id_t id)
{
    pddl_search_space_node_t node, node0;
    memset(&node, 0xab, sizeof(node));
    memcpy(&node0, &node, sizeof(node));
    int ret = pddlSearchGetNode(search, id, &node);
    assert(ret == -1);
    assert(memcmp(&node, &node0, sizeof(node)) == 0);
}

/*
 * pddlSearchGetNode() returns -1 and leaves the node untouched on an ID of
 * a state that is not stored (before and after the init step), and 0 on
 * the ID of a stored state.
 */
TEST_ONCE(search_get_node_invalid_id)
{
    pddl_fdr_t fdr;
    tinyTaskInit(&fdr, pddl_false);
    pddl_search_config_t cfg = PDDL_SEARCH_CONFIG_INIT;
    cfg.fdr.task = &fdr;
    pddl_search_t *search = pddlSearchNew(&cfg, &C.err);
    assert(search != NULL);

    // No state is stored before the init step
    assertGetNodeFails(search, 0);

    pddl_search_status_t st = pddlSearchInitStep(search, &C.err);
    assert(st == PDDL_SEARCH_CONT);
    assert(pddlSearchNumStates(search) == 1);
    pddl_search_space_node_t node;
    int ret = pddlSearchGetNode(search, 0, &node);
    assert(ret == 0);
    assert(node.id == 0);
    assertGetNodeFails(search, 1);
    assertGetNodeFails(search, PDDL_NO_STATE_ID);

    pddlSearchDel(search);
    pddlFDRFree(&fdr);
}

/** Asserts that pddlSearchGetFDRState() fails with an error on ID and
 *  leaves the state untouched */
static void assertGetFDRStateFails(pddl_search_t *search,
                                   pddl_state_id_t id)
{
    int state[2] = { -7, -7 };
    assert(!pddlErrIsSet(&C.err));
    int ret = pddlSearchGetFDRState(search, id, state, &C.err);
    assert(ret == -1);
    assert(pddlErrIsSet(&C.err));
    assert(state[0] == -7 && state[1] == -7);
    pddlErrClear(&C.err);
}

/*
 * pddlSearchGetFDRState() returns -1 with the error set and leaves the
 * state untouched on an ID of a state that is not stored (before and
 * after the init step), and 0 on the ID of a stored state.
 */
TEST_ONCE(search_get_fdr_state_invalid_id)
{
    pddl_fdr_t fdr;
    tinyTaskInit(&fdr, pddl_false);
    pddl_search_config_t cfg = PDDL_SEARCH_CONFIG_INIT;
    cfg.fdr.task = &fdr;
    pddl_search_t *search = pddlSearchNew(&cfg, &C.err);
    assert(search != NULL);

    // No state is stored before the init step
    assertGetFDRStateFails(search, 0);

    pddl_search_status_t st = pddlSearchInitStep(search, &C.err);
    assert(st == PDDL_SEARCH_CONT);
    assert(pddlSearchNumStates(search) == 1);
    int state[2] = { -1, -1 };
    int ret = pddlSearchGetFDRState(search, 0, state, &C.err);
    assert(ret == 0);
    assert(state[0] == 0 && state[1] == 0);
    assertGetFDRStateFails(search, 1);
    assertGetFDRStateFails(search, PDDL_NO_STATE_ID);

    pddlSearchDel(search);
    pddlFDRFree(&fdr);
}

/** Runs the greedy search ALG with goal-count on the tiny task with the
 *  operator y12 until the goal (2, 1) is generated before another (new)
 *  successor of the same state; the state space is dumped right after it
 *  (DUMP1) and after the next step (DUMP2), which finishes the interrupted
 *  expansion and expands the next state with EVALS evaluations of the
 *  heuristic in total. The found plan consists of the operators PLAN_OPS
 *  (3). */
static void searchDumpTinyGreedy(pddl_search_alg_t alg,
                                 const char *dump1,
                                 const char *dump2,
                                 size_t evals,
                                 const int *plan_ops)
{
    pddl_fdr_t fdr;
    tinyTaskInit(&fdr, pddl_true);
    pddl_heur_t *heur = pddlHeurGoalCount(&fdr, NULL, &C.err);
    pddl_search_config_t cfg = PDDL_SEARCH_CONFIG_INIT;
    cfg.fdr.task = &fdr;
    cfg.alg = alg;
    cfg.fdr.heur = heur;
    pddl_search_t *search = pddlSearchNew(&cfg, &C.err);
    assert(search != NULL);

    pddl_search_status_t ret = pddlSearchInitStep(search, &C.err);
    while (ret == PDDL_SEARCH_CONT)
        ret = pddlSearchStep(search, &C.err);
    assert(ret == PDDL_SEARCH_FOUND);
    assertDump(search, dump1);

    pddl_plan_op_ids_t plan;
    pddlPlanOpIDsInit(&plan);
    int eret = pddlSearchExtractPlanOpIDs(search, &plan, &C.err);
    assert(eret == 0);
    assert(planCost(&plan) == 4);
    assert(pddlIVecSize(&plan.op) == 3);
    for (int i = 0; i < 3; ++i)
        assert(pddlIVecGet(&plan.op, i) == plan_ops[i]);

    pddl_plan_op_names_t names;
    pddlPlanOpNamesInit(&names);
    eret = pddlSearchExtractPlanOpNames(search, &names, &C.err);
    assert(eret == 0);
    assert(names.op_size == 3);
    for (int i = 0; i < 3; ++i)
        assert(strcmp(names.op[i], fdr.op.op[plan_ops[i]]->name) == 0);
    assert(pddlNumExactEq(&names.cost, &plan.cost));
    pddlPlanOpNamesFree(&names);

    // The next step finishes the interrupted expansion and goes on to
    // expand the next state
    pddl_search_stat_t stat1, stat2;
    pddlSearchStat(search, &stat1);
    ret = pddlSearchStep(search, &C.err);
    assert(ret == PDDL_SEARCH_CONT);
    pddlSearchStat(search, &stat2);
    assert(stat2.steps == stat1.steps + 1);
    assert(stat2.expanded == stat1.expanded + 1);
    assert(stat2.evaluated == stat1.evaluated + evals);
    assertDump(search, dump2);

    // The plan of the found goal is still the same
    pddl_plan_op_ids_t plan2;
    pddlPlanOpIDsInit(&plan2);
    eret = pddlSearchExtractPlanOpIDs(search, &plan2, &C.err);
    assert(eret == 0);
    assert(pddlNumExactEq(&plan2.cost, &plan.cost));
    assert(pddlIVecEq(&plan2.op, &plan.op));
    pddlPlanOpIDsFree(&plan);
    pddlPlanOpIDsFree(&plan2);
    pddlSearchDel(search);
    pddlHeurDel(heur);
    pddlFDRFree(&fdr);
}

/*
 * pddlSearchWriteStateSpace() writes the expected state space of GBFS
 * right after a goal is found in the middle of an expansion and after the
 * next step, which finishes the expansion and expands the next state.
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
    const char *dump2 = ";; states: 8\n"
                        "0 -1 0 closed 0 0\n"
                        "1 0 1 open 1 0\n"
                        "2 0 2 closed 0 1\n"
                        "3 2 3 closed 1 1\n"
                        "4 2 3 open 0 2\n"
                        "5 3 4 closed 2 1\n"
                        "6 3 4 open 1 2\n"
                        "7 5 5 open 2 2\n";
    // y01, x01, x12 via the states 0, 2, 3, 5
    const int ops[3] = { 2, 0, 1 };
    // The next step evaluates the remaining successor (1, 2), and then it
    // expands the goal (2, 1) with the lowest h-value and evaluates its
    // successor (2, 2)
    searchDumpTinyGreedy(PDDL_SEARCH_GBFS, dump1, dump2, 2, ops);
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
                        "7 3 4 closed 2 1\n"
                        "8 3 3 open 2 2\n";
    // x01, x12, y01 via the states 0, 1, 3, 7
    const int ops[3] = { 0, 1, 2 };
    // Finishing the expansion uses the h-value of the expanded state, so
    // only the next expanded state, the goal (2, 1), is evaluated (its
    // successor (2, 2) is already stored with a lower g-value)
    searchDumpTinyGreedy(PDDL_SEARCH_LAZY, dump1, dump2, 1, ops);
}

/** Runs the transition-based search ALG on the tiny task whose initial
 *  state is a goal state, see search_trans_init_goal_tiny */
static void transInitGoalTiny(pddl_search_alg_t alg)
{
    pddl_fdr_t fdr;
    tinyTaskInit(&fdr, pddl_false);
    tinySetPartState(&fdr.goal, (int[]){ 0, 0, 1, 0, TINY_END });
    pddl_search_config_t cfg = PDDL_SEARCH_CONFIG_INIT;
    cfg.fdr.task = &fdr;
    cfg.alg = alg;
    pddl_search_t *search = pddlSearchNew(&cfg, &C.err);
    assert(search != NULL);

    pddl_search_status_t ret = pddlSearchInitStep(search, &C.err);
    assert(ret == PDDL_SEARCH_FOUND);
    pddl_search_stat_t stat;
    pddlSearchStat(search, &stat);
    assert(stat.expanded == 0);
    assert(stat.generated == 1 && stat.closed == 1 && stat.open == 0);

    pddl_plan_op_ids_t plan;
    pddlPlanOpIDsInit(&plan);
    int eret = pddlSearchExtractPlanOpIDs(search, &plan, &C.err);
    assert(eret == 0);
    assert(planCost(&plan) == 0);
    assert(pddlIVecSize(&plan.op) == 0);
    pddlPlanOpIDsFree(&plan);

    ret = pddlSearchStep(search, &C.err);
    assert(ret == PDDL_SEARCH_EXHAUSTED);
    pddlSearchStat(search, &stat);
    assert(stat.steps == 1 && stat.expanded == 0);
    pddlSearchDel(search);
    pddlFDRFree(&fdr);
}

/*
 * All transition-based searches on the tiny task whose initial state is a
 * goal state: the init step reports the goal without expanding the initial
 * state (a goal state is never expanded), the plan is empty, and the next
 * step finds the open list empty.
 */
TEST_ONCE(search_trans_init_goal_tiny)
{
    transInitGoalTiny(PDDL_SEARCH_TRANS_LAZY);
    transInitGoalTiny(PDDL_SEARCH_TRANS_GBFS);
    transInitGoalTiny(PDDL_SEARCH_TRANS_ASTAR);
    transInitGoalTiny(PDDL_SEARCH_TRANS_WEIGHTED_ASTAR);
}

/*
 * pddlSearchWriteStateSpace() writes the expected state space of
 * transition-based lazy GBFS with goal-count on the tiny task after the
 * init step, after two steps, at the found goal, and at the end: a state
 * is stored only when its transition is popped, and every stored state is
 * closed.
 * The search continues after each dump; after the goal, it stores one
 * more state, drops two transitions as duplicates, and is exhausted.
 */
TEST_ONCE(search_dump_tiny_trans_lazy)
{
    pddl_fdr_t fdr;
    tinyTaskInit(&fdr, pddl_false);
    pddl_heur_t *heur = pddlHeurGoalCount(&fdr, NULL, &C.err);
    pddl_search_config_t cfg = PDDL_SEARCH_CONFIG_INIT;
    cfg.fdr.task = &fdr;
    cfg.alg = PDDL_SEARCH_TRANS_LAZY;
    cfg.fdr.heur = heur;
    pddl_search_t *search = pddlSearchNew(&cfg, &C.err);
    assert(search != NULL);

    // The transitions [0, x01] and [0, y01] are pushed with h(0) = 2, but
    // nothing more is stored
    pddl_search_status_t ret = pddlSearchInitStep(search, &C.err);
    assert(ret == PDDL_SEARCH_CONT);
    assertDump(search, ";; states: 1\n"
                       "0 -1 0 closed 0 0\n");
    pddl_search_stat_t stat;
    pddlSearchStat(search, &stat);
    assert(stat.open == 2 && stat.expanded == 1 && stat.evaluated == 1);

    // [0, x01] stores (1, 0) (h = 2), [0, y01] stores (0, 1) (h = 1)
    for (int i = 0; i < 2; ++i){
        ret = pddlSearchStep(search, &C.err);
        assert(ret == PDDL_SEARCH_CONT);
    }
    assertDump(search, ";; states: 3\n"
                       "0 -1 0 closed 0 0\n"
                       "1 0 1 closed 1 0\n"
                       "2 0 2 closed 0 1\n");

    // [2, x01] stores (1, 1) (h = 1), [3, x12] stores the goal (2, 1),
    // which is neither evaluated nor expanded
    while (ret == PDDL_SEARCH_CONT)
        ret = pddlSearchStep(search, &C.err);
    assert(ret == PDDL_SEARCH_FOUND);
    const char *dump_found = ";; states: 5\n"
                             "0 -1 0 closed 0 0\n"
                             "1 0 1 closed 1 0\n"
                             "2 0 2 closed 0 1\n"
                             "3 2 3 closed 1 1\n"
                             "4 3 4 closed 2 1\n";
    assertDump(search, dump_found);
    pddlSearchStat(search, &stat);
    assert(stat.steps == 4 && stat.expanded == 4 && stat.evaluated == 4);
    assert(stat.dropped_duplicates == 0 && stat.reopen == 0);

    // y01, x01, x12 via the states 0, 2, 3, 4
    pddl_plan_op_ids_t plan;
    pddlPlanOpIDsInit(&plan);
    int eret = pddlSearchExtractPlanOpIDs(search, &plan, &C.err);
    assert(eret == 0);
    assert(planCost(&plan) == 4);
    assert(pddlIVecSize(&plan.op) == 3);
    assert(pddlIVecGet(&plan.op, 0) == 2);
    assert(pddlIVecGet(&plan.op, 1) == 0);
    assert(pddlIVecGet(&plan.op, 2) == 1);
    pddlPlanOpIDsFree(&plan);

    // [1, x12] stores (2, 0) (h = 1); [5, y01] reaches the goal (2, 1)
    // with g = 4 and [1, y01] reaches (1, 1) with g = 3, so both are
    // dropped as duplicates; then the open list is empty
    ret = pddlSearchStep(search, &C.err);
    while (ret == PDDL_SEARCH_CONT)
        ret = pddlSearchStep(search, &C.err);
    assert(ret == PDDL_SEARCH_EXHAUSTED);
    assertDump(search, ";; states: 6\n"
                       "0 -1 0 closed 0 0\n"
                       "1 0 1 closed 1 0\n"
                       "2 0 2 closed 0 1\n"
                       "3 2 3 closed 1 1\n"
                       "4 3 4 closed 2 1\n"
                       "5 1 2 closed 2 0\n");
    pddlSearchStat(search, &stat);
    assert(stat.steps == 8 && stat.generated == 6 && stat.closed == 6);
    assert(stat.expanded == 5 && stat.evaluated == 5);
    assert(stat.dropped_duplicates == 2 && stat.popped_duplicates == 2);
    assert(stat.reopen == 0 && stat.open == 0);

    pddlSearchDel(search);
    pddlHeurDel(heur);
    pddlFDRFree(&fdr);
}

/*
 * pddlSearchWriteStateSpace() writes the expected state space of
 * transition-based eager GBFS with goal-count on the tiny task after the
 * init step, after two steps, at the found goal, and at the end: every
 * successor is evaluated when its transition is pushed, but stored only
 * when the transition is popped, and every stored state is closed.
 * The search continues after the goal; it stores two more states, skips
 * two successors that are already stored with the same g-values without
 * evaluating them, and is exhausted.
 */
TEST_ONCE(search_dump_tiny_trans_gbfs)
{
    pddl_fdr_t fdr;
    tinyTaskInit(&fdr, pddl_false);
    pddl_heur_t *heur = pddlHeurGoalCount(&fdr, NULL, &C.err);
    pddl_search_config_t cfg = PDDL_SEARCH_CONFIG_INIT;
    cfg.fdr.task = &fdr;
    cfg.alg = PDDL_SEARCH_TRANS_GBFS;
    cfg.fdr.heur = heur;
    pddl_search_t *search = pddlSearchNew(&cfg, &C.err);
    assert(search != NULL);

    // [0, x01] is pushed with h(1, 0) = 2 and [0, y01] with h(0, 1) = 1,
    // but nothing more is stored
    pddl_search_status_t ret = pddlSearchInitStep(search, &C.err);
    assert(ret == PDDL_SEARCH_CONT);
    assertDump(search, ";; states: 1\n"
                       "0 -1 0 closed 0 0\n");
    pddl_search_stat_t stat;
    pddlSearchStat(search, &stat);
    assert(stat.open == 2 && stat.expanded == 1 && stat.evaluated == 3);

    // [0, y01] stores (0, 1) and pushes [1, x01] with h(1, 1) = 1;
    // [1, x01] stores (1, 1) and pushes [2, x12] with h(2, 1) = 0
    for (int i = 0; i < 2; ++i){
        ret = pddlSearchStep(search, &C.err);
        assert(ret == PDDL_SEARCH_CONT);
    }
    assertDump(search, ";; states: 3\n"
                       "0 -1 0 closed 0 0\n"
                       "1 0 2 closed 0 1\n"
                       "2 1 3 closed 1 1\n");
    pddlSearchStat(search, &stat);
    assert(stat.open == 2 && stat.expanded == 3 && stat.evaluated == 5);

    // [2, x12] stores the goal (2, 1), which is not expanded
    ret = pddlSearchStep(search, &C.err);
    assert(ret == PDDL_SEARCH_FOUND);
    assertDump(search, ";; states: 4\n"
                       "0 -1 0 closed 0 0\n"
                       "1 0 2 closed 0 1\n"
                       "2 1 3 closed 1 1\n"
                       "3 2 4 closed 2 1\n");
    pddlSearchStat(search, &stat);
    assert(stat.steps == 3 && stat.expanded == 3 && stat.evaluated == 5);
    assert(stat.open == 1 && stat.dropped_duplicates == 0);

    // y01, x01, x12 via the states 0, 1, 2, 3
    pddl_plan_op_ids_t plan;
    pddlPlanOpIDsInit(&plan);
    int eret = pddlSearchExtractPlanOpIDs(search, &plan, &C.err);
    assert(eret == 0);
    assert(planCost(&plan) == 4);
    assert(pddlIVecSize(&plan.op) == 3);
    assert(pddlIVecGet(&plan.op, 0) == 2);
    assert(pddlIVecGet(&plan.op, 1) == 0);
    assert(pddlIVecGet(&plan.op, 2) == 1);
    pddlPlanOpIDsFree(&plan);

    // [0, x01] stores (1, 0) and pushes [4, x12] with h(2, 0) = 1, but its
    // successor (1, 1) via y01 is stored with the same g-value 3, so it is
    // skipped without evaluation; [4, x12] stores (2, 0), whose successor
    // the goal (2, 1) via y01 is stored with the same g-value 4, so it is
    // skipped as well; then the open list is empty
    ret = pddlSearchStep(search, &C.err);
    while (ret == PDDL_SEARCH_CONT)
        ret = pddlSearchStep(search, &C.err);
    assert(ret == PDDL_SEARCH_EXHAUSTED);
    assertDump(search, ";; states: 6\n"
                       "0 -1 0 closed 0 0\n"
                       "1 0 2 closed 0 1\n"
                       "2 1 3 closed 1 1\n"
                       "3 2 4 closed 2 1\n"
                       "4 0 1 closed 1 0\n"
                       "5 4 2 closed 2 0\n");
    pddlSearchStat(search, &stat);
    assert(stat.steps == 6 && stat.generated == 6 && stat.closed == 6);
    assert(stat.expanded == 5 && stat.evaluated == 6);
    assert(stat.dropped_duplicates == 2 && stat.popped_duplicates == 0);
    assert(stat.reopen == 0 && stat.open == 0);

    pddlSearchDel(search);
    pddlHeurDel(heur);
    pddlFDRFree(&fdr);
}

/*
 * pddlSearchWriteStateSpace() writes the expected state space of blind
 * transition-based A* on the tiny task after the init step, after two
 * steps, at the found goal, and at the end: transitions are popped in the
 * order of the g-values of their successors (FIFO on ties), a state is
 * stored only when its transition is popped, and every stored state is
 * closed. No successor is stored yet when it is generated, so nothing is
 * skipped before the evaluation; a popped transition reaching a stored
 * state with the same g-value is dropped as a duplicate, and nothing is
 * re-opened.
 */
TEST_ONCE(search_dump_tiny_trans_astar)
{
    pddl_fdr_t fdr;
    tinyTaskInit(&fdr, pddl_false);
    pddl_heur_t *heur = pddlHeurBlind();
    pddl_search_config_t cfg = PDDL_SEARCH_CONFIG_INIT;
    cfg.fdr.task = &fdr;
    cfg.alg = PDDL_SEARCH_TRANS_ASTAR;
    cfg.fdr.heur = heur;
    pddl_search_t *search = pddlSearchNew(&cfg, &C.err);
    assert(search != NULL);

    // [0, x01] is pushed with f = 1 and [0, y01] with f = 2, but nothing
    // more is stored
    pddl_search_status_t ret = pddlSearchInitStep(search, &C.err);
    assert(ret == PDDL_SEARCH_CONT);
    assertDump(search, ";; states: 1\n"
                       "0 -1 0 closed 0 0\n");
    pddl_search_stat_t stat;
    pddlSearchStat(search, &stat);
    assert(stat.open == 2 && stat.expanded == 1 && stat.evaluated == 3);

    // [0, x01] stores (1, 0) and pushes [1, x12] (f = 2) and [1, y01]
    // (f = 3); [0, y01] (f = 2, pushed before [1, x12]) stores (0, 1) and
    // pushes [2, x01] (f = 3)
    for (int i = 0; i < 2; ++i){
        ret = pddlSearchStep(search, &C.err);
        assert(ret == PDDL_SEARCH_CONT);
    }
    assertDump(search, ";; states: 3\n"
                       "0 -1 0 closed 0 0\n"
                       "1 0 1 closed 1 0\n"
                       "2 0 2 closed 0 1\n");
    pddlSearchStat(search, &stat);
    assert(stat.open == 3 && stat.expanded == 3 && stat.evaluated == 6);

    // [1, x12] stores (2, 0) and pushes [3, y01] (f = 4); [1, y01] stores
    // (1, 1) and pushes [4, x12] (f = 4); [2, x01] reaches (1, 1) with the
    // same g-value 3, so it is dropped; [3, y01] stores the goal (2, 1)
    while (ret == PDDL_SEARCH_CONT)
        ret = pddlSearchStep(search, &C.err);
    assert(ret == PDDL_SEARCH_FOUND);
    const char *dump_found = ";; states: 6\n"
                             "0 -1 0 closed 0 0\n"
                             "1 0 1 closed 1 0\n"
                             "2 0 2 closed 0 1\n"
                             "3 1 2 closed 2 0\n"
                             "4 1 3 closed 1 1\n"
                             "5 3 4 closed 2 1\n";
    assertDump(search, dump_found);
    pddlSearchStat(search, &stat);
    assert(stat.steps == 6 && stat.expanded == 5 && stat.evaluated == 8);
    assert(stat.dropped_duplicates == 1 && stat.popped_duplicates == 1);
    assert(stat.reopen == 0 && stat.open == 1);

    // x01, x12, y01 via the states 0, 1, 3, 5
    pddl_plan_op_ids_t plan;
    pddlPlanOpIDsInit(&plan);
    int eret = pddlSearchExtractPlanOpIDs(search, &plan, &C.err);
    assert(eret == 0);
    assert(planCost(&plan) == 4);
    assert(pddlIVecSize(&plan.op) == 3);
    assert(pddlIVecGet(&plan.op, 0) == 0);
    assert(pddlIVecGet(&plan.op, 1) == 1);
    assert(pddlIVecGet(&plan.op, 2) == 2);
    pddlPlanOpIDsFree(&plan);

    // [4, x12] reaches the goal with the same g-value 4, so it is dropped;
    // then the open list is empty
    ret = pddlSearchStep(search, &C.err);
    while (ret == PDDL_SEARCH_CONT)
        ret = pddlSearchStep(search, &C.err);
    assert(ret == PDDL_SEARCH_EXHAUSTED);
    assertDump(search, dump_found);
    pddlSearchStat(search, &stat);
    assert(stat.steps == 8 && stat.generated == 6 && stat.closed == 6);
    assert(stat.expanded == 5 && stat.evaluated == 8);
    assert(stat.dropped_duplicates == 2 && stat.popped_duplicates == 2);
    assert(stat.reopen == 0 && stat.open == 0);

    pddlSearchDel(search);
    pddlHeurDel(heur);
    pddlFDRFree(&fdr);
}
