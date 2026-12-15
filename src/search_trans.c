/***
 * Copyright (c)2026 Daniel Fiser <danfis@danfis.cz>. All rights reserved.
 * This file is part of cpddl licensed under 3-clause BSD License (see file
 * LICENSE, or https://opensource.org/licenses/BSD-3-Clause)
 */

/*
 * Tests of the transition-based best-first searches (PDDL_SEARCH_TRANS_*)
 * on FDR tasks. The tests on the tiny task, and the tests of A* with upper
 * bounds, saturated costs and the anytime mode, are in search.c next to the
 * tests of the other algorithms, the tests of the lifted searches are in
 * lifted_search.c.
 */

#include "test.h"
#include "context.h"
#include <assert.h>
#include <string.h>

/** Returns the cost of PLAN, which must be a plain integer */
static int planCost(const pddl_plan_op_ids_t *plan)
{
    assert(pddlNumIsPlainInt(&plan->cost) && plan->cost.delta == 0);
    return plan->cost.val.i;
}

/** Extracts the plan of the latest goal of SEARCH both as operator IDs and
 *  as operator names, asserts that both are the same plan and that it is
 *  valid, and returns its cost */
static int extractPlanCost(pddl_search_t *search)
{
    pddl_plan_op_ids_t plan;
    pddlPlanOpIDsInit(&plan);
    int ret = pddlSearchExtractPlanOpIDs(search, &plan, &C.err);
    assert(ret == 0);

    pddl_plan_op_names_t names;
    pddlPlanOpNamesInit(&names);
    ret = pddlSearchExtractPlanOpNames(search, &names, &C.err);
    assert(ret == 0);
    assert(names.op_size == pddlIVecSize(&plan.op));
    for (int i = 0; i < names.op_size; ++i){
        int op_id = pddlIVecGet(&plan.op, i);
        assert(strcmp(names.op[i], C.fdr.op.op[op_id]->name) == 0);
    }
    assert(pddlNumExactEq(&names.cost, &plan.cost));

    int val = validatePlanOpNames(&names);
    assert(val == 0);
    pddlPlanOpNamesFree(&names);

    int cost = planCost(&plan);
    pddlPlanOpIDsFree(&plan);
    return cost;
}

/**
 * Asserts the identities of the statistics STAT of the transition-based
 * search ALG that ended with STATUS; BOUND_IS_INF is true if the
 * upper bound on the plan cost was infinite during the whole search:
 * - every stored state is closed;
 * - the open list is empty if the search is exhausted;
 * - with an infinite bound, nothing is pruned, and every step pops one
 *   transition, which either stores a new state, re-opens a stored state,
 *   or is dropped as a duplicate (.popped_duplicates), except a last step
 *   that finds the open list empty (the initial state is stored without a
 *   transition);
 * - lazy evaluation evaluates only the initial state and accepted states,
 *   and drops duplicates only when they are popped;
 * - with an infinite bound, eager evaluation (with a main heuristic, by
 *   all algorithms except PDDL_SEARCH_TRANS_LAZY) evaluates the initial
 *   state and every generated successor that is not skipped as a
 *   duplicate (.dropped_duplicates - .popped_duplicates), and every
 *   evaluated successor is either skipped as a dead end or pushed, and
 *   every pushed transition is either popped (see above) or still open.
 */
static void checkTransStat(const pddl_search_stat_t *stat,
                           pddl_search_status_t status,
                           pddl_search_alg_t alg,
                           pddl_bool_t bound_is_inf)
{
    assert(stat->closed == stat->generated);
    assert(stat->popped_duplicates <= stat->dropped_duplicates);
    if (status == PDDL_SEARCH_EXHAUSTED)
        assert(stat->open == 0);

    if (bound_is_inf){
        assert(stat->pruned_by_upper_bound == 0);
        size_t popped = stat->generated - 1 + stat->reopen
                            + stat->popped_duplicates;
        if (stat->steps == 0){
            // The search ended in the init step
            assert(stat->generated == 1);
        }else if (status == PDDL_SEARCH_FOUND){
            assert(stat->steps == popped);
        }else{
            assert(status == PDDL_SEARCH_EXHAUSTED);
            assert(stat->steps == popped + 1);
        }
    }

    if (alg == PDDL_SEARCH_TRANS_LAZY){
        assert(stat->evaluated <= stat->generated + stat->reopen);
        assert(stat->popped_duplicates == stat->dropped_duplicates);
    }

    if (alg != PDDL_SEARCH_TRANS_LAZY && bound_is_inf){
        if (stat->steps == 0){
            // The initial state was not expanded
            assert(stat->evaluated <= 1);
        }else{
            // The initial state is counted in .generated
            assert(stat->evaluated == stat->dead_end + stat->generated
                                        + stat->reopen
                                        + stat->popped_duplicates
                                        + stat->open);
        }
    }
}

/**
 * Runs the search configured by CFG to the end, checks its statistics
 * (see checkTransStat()) and stores them in STAT. Returns the cost of the
 * found (and validated) plan, or -1 if the search is exhausted.
 */
static int runTrans(const pddl_search_config_t *cfg, pddl_search_stat_t *stat)
{
    pddl_search_t *search = pddlSearchNew(cfg, &C.err);
    assert(search != NULL);
    pddl_search_status_t st = pddlSearchInitStep(search, &C.err);
    while (st == PDDL_SEARCH_CONT)
        st = pddlSearchStep(search, &C.err);
    pddlSearchLogFullStats(search, &C.err);
    pddlSearchStat(search, stat);
    checkTransStat(stat, st, cfg->alg,
                   pddlNumIsPosInf(&cfg->plan_cost_upper_bound));

    int cost = -1;
    if (st == PDDL_SEARCH_FOUND){
        cost = extractPlanCost(search);
    }else{
        assert(st == PDDL_SEARCH_EXHAUSTED);
    }
    pddlSearchDel(search);
    return cost;
}

/**
 * Runs the transition-based search ALG with the weight H_WEIGHT, the
 * heuristic HEUR, and the tie-breaking heuristic TB_HEUR if not NULL;
 * returns the cost of the found plan (-1 if the search is exhausted) and
 * stores its statistics in STAT. The heuristics are deleted here.
 */
static int transRun(pddl_search_alg_t alg,
                    int h_weight,
                    pddl_heur_t *heur,
                    pddl_heur_t *tb_heur,
                    pddl_search_stat_t *stat)
{
    assert(heur != NULL);
    pddl_search_config_t cfg = PDDL_SEARCH_CONFIG_INIT;
    cfg.fdr.task = &C.fdr;
    cfg.alg = alg;
    cfg.h_weight = h_weight;
    cfg.fdr.heur = heur;
    if (tb_heur != NULL){
        cfg.fdr.tb_heurs[0] = tb_heur;
        cfg.fdr.tb_heurs_size = 1;
    }

    int cost = runTrans(&cfg, stat);
    pddlHeurDel(heur);
    if (tb_heur != NULL)
        pddlHeurDel(tb_heur);
    return cost;
}

/**
 * Runs the transition-based search ALG with the weight H_WEIGHT, the
 * heuristic HEUR (and the tie-breaking heuristic TB_HEUR if not NULL) and
 * checks that it finds a valid plan not cheaper than the optimal one on a
 * solvable task, or that it is exhausted on an unsolvable one (printing
 * "Unsolvable"). The heuristics are deleted here.
 */
static void transSuboptimal(pddl_search_alg_t alg,
                            int h_weight,
                            pddl_heur_t *heur,
                            pddl_heur_t *tb_heur)
{
    pddl_search_stat_t stat;
    int cost = transRun(alg, h_weight, heur, tb_heur, &stat);
    if (cost >= 0){
        if (C.optimal_cost >= 0)
            assert(cost >= C.optimal_cost);
    }else{
        assert(C.optimal_cost < 0);
        printf("Unsolvable\n");
    }
}

/**
 * Runs the transition-based greedy search ALG with the heuristic HEUR and
 * the tie-breaking heuristic TB_HEUR (if not NULL), see transSuboptimal().
 */
static void transGreedy(pddl_search_alg_t alg,
                        pddl_heur_t *heur,
                        pddl_heur_t *tb_heur)
{
    transSuboptimal(alg, 1, heur, tb_heur);
}

/**
 * Runs transition-based A* with the heuristic HEUR (and the tie-breaking
 * heuristic TB_HEUR if not NULL), which must be admissible, and prints the
 * cost of the found plan ("Cost: ...", asserting that it is the optimal
 * cost if known) or "Unsolvable", as A* does in search.c (so the outputs
 * of both are the same). The statistics are stored in STAT. The
 * heuristics are deleted here.
 */
static void transOptimal(pddl_heur_t *heur,
                         pddl_heur_t *tb_heur,
                         pddl_search_stat_t *stat)
{
    int cost = transRun(PDDL_SEARCH_TRANS_ASTAR, 1, heur, tb_heur, stat);
    if (cost >= 0){
        printf("Cost: %d\n", cost);
        if (C.optimal_cost >= 0)
            assert(cost == C.optimal_cost);
    }else{
        assert(C.optimal_cost < 0);
        printf("Unsolvable\n");
    }
}

/*
 * Transition-based lazy GBFS with FF finds a valid plan (not cheaper than
 * the optimal one) iff the task is solvable, and its statistics satisfy
 * the identities of checkTransStat().
 */
TEST(search_trans_lazy_ff, search)
{
    transGreedy(PDDL_SEARCH_TRANS_LAZY, pddlHeurHFF(&C.fdr, &C.err), NULL);
}

/*
 * Transition-based lazy GBFS with h^add: the same as search_trans_lazy_ff.
 */
TEST(search_trans_lazy_add, search)
{
    transGreedy(PDDL_SEARCH_TRANS_LAZY, pddlHeurHAdd(&C.fdr, &C.err), NULL);
}

/*
 * Transition-based lazy GBFS with FF as the main heuristic and h^add as the
 * tie-breaking heuristic: the same as search_trans_lazy_ff.
 */
TEST(search_trans_lazy_ff_tb_add, search)
{
    transGreedy(PDDL_SEARCH_TRANS_LAZY, pddlHeurHFF(&C.fdr, &C.err),
                pddlHeurHAdd(&C.fdr, &C.err));
}

/**
 * Asserts that the transition-based greedy search ALG with FF never
 * re-opens stored states by default, and that with
 * pddl_search_config_t.greedy_reopen_closed_states it finds a valid plan
 * (not cheaper than the optimal one) iff the default configuration does.
 */
static void transGreedyReopen(pddl_search_alg_t alg)
{
    pddl_search_config_t cfg = PDDL_SEARCH_CONFIG_INIT;
    cfg.fdr.task = &C.fdr;
    cfg.alg = alg;
    assert(!cfg.greedy_reopen_closed_states);
    cfg.fdr.heur = pddlHeurHFF(&C.fdr, &C.err);
    assert(cfg.fdr.heur != NULL);
    pddl_search_stat_t stat;
    int cost = runTrans(&cfg, &stat);
    assert(stat.reopen == 0);
    pddlHeurDel(cfg.fdr.heur);

    cfg.greedy_reopen_closed_states = pddl_true;
    cfg.fdr.heur = pddlHeurHFF(&C.fdr, &C.err);
    assert(cfg.fdr.heur != NULL);
    pddl_search_stat_t stat_reopen;
    int cost_reopen = runTrans(&cfg, &stat_reopen);
    pddlHeurDel(cfg.fdr.heur);

    assert((cost < 0) == (cost_reopen < 0));
    if (cost_reopen < 0){
        assert(C.optimal_cost < 0);
    }else if (C.optimal_cost >= 0){
        assert(cost_reopen >= C.optimal_cost);
    }
}

/*
 * Transition-based lazy GBFS with FF re-opens stored states only if
 * configured to do so (see transGreedyReopen()).
 */
TEST(search_trans_lazy_ff_reopen, search)
{
    transGreedyReopen(PDDL_SEARCH_TRANS_LAZY);
}

/**
 * Runs the transition-based greedy search ALG with FF with or without
 * re-opening (REOPEN) in the anytime mode: after every found plan, it
 * validates the plan, asserts that it is strictly cheaper than the previous
 * one, lowers the upper bound on the plan cost to cost - eps, and continues
 * the search. It asserts that the search ends with PDDL_SEARCH_EXHAUSTED
 * after at least one plan, and that the last plan is optimal with
 * re-opening (the search is complete within the bound) and not cheaper than
 * the optimal one without it. Only tasks with a known optimal cost are
 * used.
 */
static void transAnytimeGreedy(pddl_search_alg_t alg, pddl_bool_t reopen)
{
    if (C.optimal_cost < 0)
        return;

    pddl_heur_t *heur = pddlHeurHFF(&C.fdr, &C.err);
    assert(heur != NULL);
    pddl_search_config_t cfg = PDDL_SEARCH_CONFIG_INIT;
    cfg.fdr.task = &C.fdr;
    cfg.alg = alg;
    cfg.fdr.heur = heur;
    cfg.greedy_reopen_closed_states = reopen;

    pddl_search_t *search = pddlSearchNew(&cfg, &C.err);
    assert(search != NULL);
    int num_plans = 0;
    int last_cost = -1;
    pddl_search_status_t st = pddlSearchInitStep(search, &C.err);
    for (;;){
        while (st == PDDL_SEARCH_CONT)
            st = pddlSearchStep(search, &C.err);
        if (st != PDDL_SEARCH_FOUND)
            break;

        int cost = extractPlanCost(search);
        assert(last_cost < 0 || cost < last_cost);
        last_cost = cost;
        ++num_plans;

        pddl_num_t bound;
        pddlNumSetIntDelta(&bound, last_cost, -1);
        pddlSearchSetPlanCostUpperBound(search, &bound);
        st = pddlSearchStep(search, &C.err);
    }
    pddlSearchLogFullStats(search, &C.err);
    switch (st){
    case PDDL_SEARCH_CONT:
    case PDDL_SEARCH_FOUND:
    case PDDL_SEARCH_ERR:
        assert(0);
        break;
    case PDDL_SEARCH_EXHAUSTED:
        break;
    }
    pddl_search_stat_t stat;
    pddlSearchStat(search, &stat);
    checkTransStat(&stat, st, alg, pddl_false);
    pddlSearchDel(search);
    pddlHeurDel(heur);

    assert(num_plans >= 1);
    if (reopen){
        assert(last_cost == C.optimal_cost);
    }else{
        assert(last_cost >= C.optimal_cost);
    }
}

/*
 * Anytime transition-based lazy GBFS with FF finds plans with strictly
 * decreasing costs, never cheaper than the optimal cost, and ends with
 * PDDL_SEARCH_EXHAUSTED. Only tasks with a known optimal cost are used.
 */
TEST(search_anytime_trans_lazy_ff, search)
{
    transAnytimeGreedy(PDDL_SEARCH_TRANS_LAZY, pddl_false);
}

/*
 * Anytime transition-based lazy GBFS with FF and re-opening ends with an
 * optimal plan, i.e., no state within the bound is lost by not expanding
 * the goal states.
 */
TEST(search_anytime_trans_lazy_ff_reopen, search)
{
    transAnytimeGreedy(PDDL_SEARCH_TRANS_LAZY, pddl_true);
}

/*
 * Transition-based eager GBFS with FF: the same as search_trans_lazy_ff.
 */
TEST(search_trans_gbfs_ff, search)
{
    transGreedy(PDDL_SEARCH_TRANS_GBFS, pddlHeurHFF(&C.fdr, &C.err), NULL);
}

/*
 * Transition-based eager GBFS with h^add: the same as search_trans_lazy_ff.
 */
TEST(search_trans_gbfs_add, search)
{
    transGreedy(PDDL_SEARCH_TRANS_GBFS, pddlHeurHAdd(&C.fdr, &C.err), NULL);
}

/*
 * Transition-based eager GBFS with FF as the main heuristic and h^add as
 * the tie-breaking heuristic: the same as search_trans_lazy_ff.
 */
TEST(search_trans_gbfs_ff_tb_add, search)
{
    transGreedy(PDDL_SEARCH_TRANS_GBFS, pddlHeurHFF(&C.fdr, &C.err),
                pddlHeurHAdd(&C.fdr, &C.err));
}

/*
 * Transition-based eager GBFS with FF re-opens stored states only if
 * configured to do so (see transGreedyReopen()).
 */
TEST(search_trans_gbfs_ff_reopen, search)
{
    transGreedyReopen(PDDL_SEARCH_TRANS_GBFS);
}

/*
 * Anytime transition-based eager GBFS with FF: the same as
 * search_anytime_trans_lazy_ff.
 */
TEST(search_anytime_trans_gbfs_ff, search)
{
    transAnytimeGreedy(PDDL_SEARCH_TRANS_GBFS, pddl_false);
}

/*
 * Anytime transition-based eager GBFS with FF and re-opening: the same as
 * search_anytime_trans_lazy_ff_reopen.
 */
TEST(search_anytime_trans_gbfs_ff_reopen, search)
{
    transAnytimeGreedy(PDDL_SEARCH_TRANS_GBFS, pddl_true);
}

/*
 * Blind transition-based A* finds an optimal plan, or proves the task
 * unsolvable (with the same output as search_blind), and never re-opens a
 * stored state, because the blind heuristic is consistent.
 */
TEST(search_trans_astar_blind, search)
{
    pddl_search_stat_t stat;
    transOptimal(pddlHeurBlind(), NULL, &stat);
    assert(stat.reopen == 0);
}

/*
 * Transition-based A* with LM-cut finds an optimal plan, or proves the
 * task unsolvable (with the same output as search_astar_lmc).
 */
TEST(search_trans_astar_lmc, search)
{
    pddl_search_stat_t stat;
    transOptimal(pddlHeurLMCut(&C.fdr, &C.err), NULL, &stat);
}

/*
 * Transition-based A* with LM-cut and FF as the tie-breaking heuristic:
 * the same as search_trans_astar_lmc.
 */
TEST(search_trans_astar_lmc_tb_ff, search)
{
    pddl_search_stat_t stat;
    transOptimal(pddlHeurLMCut(&C.fdr, &C.err),
                 pddlHeurHFF(&C.fdr, &C.err), &stat);
}

/*
 * Transition-based weighted A* with FF and the weight 2 finds a valid plan
 * (not cheaper than the optimal one) iff the task is solvable, and its
 * statistics satisfy the identities of checkTransStat().
 */
TEST(search_trans_wastar_ff, search)
{
    transSuboptimal(PDDL_SEARCH_TRANS_WEIGHTED_ASTAR, 2,
                    pddlHeurHFF(&C.fdr, &C.err), NULL);
}
