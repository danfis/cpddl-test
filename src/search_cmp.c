/***
 * Copyright (c)2026 Daniel Fiser <danfis@danfis.cz>. All rights reserved.
 * This file is part of cpddl licensed under 3-clause BSD License (see file
 * LICENSE, or https://opensource.org/licenses/BSD-3-Clause)
 */

/*
 * TEMPORARY comparison tests of the two implementations of the ground
 * search: the existing one and the one on the search backend
 * (pddl_search_config_t.use_backend). Each test runs the same
 * configuration with both implementations in lock-step and asserts that
 * they behave in exactly the same way: the same status of every step, the
 * same plans, the same statistics, and byte-equal dumps of the state
 * spaces (pddlSearchWriteStateSpace()) at the end of the search or after
 * CMP_MAX_STEPS steps, whichever comes first.
 *
 * The tests are removed once the new implementation replaces the existing
 * one. They print nothing.
 */

#include "test.h"
#include "context.h"
#include <assert.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>

/** Maximum number of steps of the compared searches */
#define CMP_MAX_STEPS 20000

/** Creates a new heuristic object */
typedef pddl_heur_t *(*cmp_heur_new_fn)(void);

static pddl_heur_t *heurBlind(void)
{
    return pddlHeurBlind();
}

static pddl_heur_t *heurLMCut(void)
{
    return pddlHeurLMCut(&C.fdr, &C.err);
}

static pddl_heur_t *heurHMax(void)
{
    return pddlHeurHMax(&C.fdr, &C.err);
}

static pddl_heur_t *heurFF(void)
{
    return pddlHeurHFF(&C.fdr, &C.err);
}

static pddl_heur_t *heurGoalCount(void)
{
    return pddlHeurGoalCount(&C.fdr, NULL, &C.err);
}

static pddl_heur_t *heurDeadEnd(void)
{
    return pddlHeurDeadEnd();
}

/** Compared configuration */
struct cmp {
    /** Base configuration; .use_backend and the heuristics are set by
     *  cmpRun() */
    pddl_search_config_t cfg;
    /** Constructor of the main heuristic; NULL for no heuristic */
    cmp_heur_new_fn heur;
    /** Constructors of the tie-breaking heuristics */
    cmp_heur_new_fn tb_heur[PDDL_SEARCH_MAX_TIE_BREAKERS];
    /** Number of tie-breaking heuristics */
    int tb_heur_size;
    /** If true, the search continues after every found plan with the
     *  upper bound lowered to the plan cost minus epsilon */
    pddl_bool_t anytime;
};
typedef struct cmp cmp_t;

/** Initializes C with the default configuration on C.fdr */
static void cmpInit(cmp_t *c, pddl_search_alg_t alg, cmp_heur_new_fn heur)
{
    pddl_search_config_t cfg = PDDL_SEARCH_CONFIG_INIT;
    memset(c, 0, sizeof(*c));
    c->cfg = cfg;
    c->cfg.fdr = &C.fdr;
    c->cfg.alg = alg;
    c->heur = heur;
}

/** Asserts that the two plans are equal */
static void assertPlanEq(const pddl_plan_t *a, const pddl_plan_t *b)
{
    assert(a->cost == b->cost);
    assert(a->length == b->length);
    assert(pddlIVecSize(&a->op) == pddlIVecSize(&b->op));
    for (int i = 0; i < pddlIVecSize(&a->op); ++i)
        assert(pddlIVecGet(&a->op, i) == pddlIVecGet(&b->op, i));
    assert(a->state_size == b->state_size);
    for (int i = 0; i < a->state_size; ++i)
        assert(a->state[i] == b->state[i]);
}

/** Asserts that the two statistics are equal */
static void assertStatEq(const pddl_search_stat_t *a,
                         const pddl_search_stat_t *b)
{
    assert(a->steps == b->steps);
    assert(a->expanded == b->expanded);
    assert(a->expanded_before_last_f_layer == b->expanded_before_last_f_layer);
    assert(a->evaluated == b->evaluated);
    assert(a->generated == b->generated);
    assert(a->open == b->open);
    assert(a->closed == b->closed);
    assert(a->reopen == b->reopen);
    assert(a->dead_end == b->dead_end);
    assert(a->dead_end_before_last_f_layer == b->dead_end_before_last_f_layer);
    assert(pddlNumExactEq(&a->last_f_value, &b->last_f_value));
    assert(a->pruned_by_upper_bound == b->pruned_by_upper_bound);
}

/** Writes the state space of S into a new temporary file */
static FILE *dump(pddl_search_t *s)
{
    FILE *f = tmpfile();
    assert(f != NULL);
    int ret = pddlSearchWriteStateSpace(s, f, &C.err);
    assert(ret == 0);
    rewind(f);
    return f;
}

/** Asserts that the dumps of the state spaces of A and B are byte-equal */
static void assertDumpEq(pddl_search_t *a, pddl_search_t *b)
{
    FILE *fa = dump(a);
    FILE *fb = dump(b);
    char bufa[4096], bufb[4096];
    size_t sizea, sizeb;
    do {
        sizea = fread(bufa, 1, sizeof(bufa), fa);
        sizeb = fread(bufb, 1, sizeof(bufb), fb);
        assert(sizea == sizeb);
        assert(memcmp(bufa, bufb, sizea) == 0);
    } while (sizea > 0);
    fclose(fa);
    fclose(fb);
}

/** Extracts the plans of both searches, asserts they are equal and valid
 *  plans of FDR, and returns their cost */
static int assertPlansEq(pddl_search_t *s[2], const pddl_fdr_t *fdr)
{
    pddl_plan_t plan[2];
    for (int k = 0; k < 2; ++k){
        pddlPlanInit(plan + k);
        int ret = pddlSearchExtractPlan(s[k], plan + k, &C.err);
        assert(ret == 0);
    }
    assertPlanEq(plan + 0, plan + 1);
    int val = validateGroundPlan(fdr, plan + 0);
    assert(val == 0);
    int cost = plan[0].cost;
    pddlPlanFree(plan + 0);
    pddlPlanFree(plan + 1);
    return cost;
}

/*
 * Runs the configuration C with both implementations in lock-step, see the
 * top of this file.
 */
static void cmpRun(const cmp_t *c)
{
    pddl_search_config_t cfg[2];
    pddl_heur_t *heur[2][1 + PDDL_SEARCH_MAX_TIE_BREAKERS];
    pddl_search_t *s[2];
    for (int k = 0; k < 2; ++k){
        cfg[k] = c->cfg;
        cfg[k].use_backend = (k == 1);
        // Each search gets its own heuristic objects, because some
        // heuristics cache values by the state ID
        heur[k][0] = (c->heur != NULL ? c->heur() : NULL);
        cfg[k].heur = heur[k][0];
        cfg[k].tb_heurs_size = c->tb_heur_size;
        for (int i = 0; i < c->tb_heur_size; ++i){
            heur[k][1 + i] = c->tb_heur[i]();
            cfg[k].tb_heurs[i] = heur[k][1 + i];
        }
        s[k] = pddlSearchNew(cfg + k, &C.err);
        assert(s[k] != NULL);
    }

    pddl_search_status_t st[2];
    st[0] = pddlSearchInitStep(s[0], &C.err);
    st[1] = pddlSearchInitStep(s[1], &C.err);
    assert(st[0] == st[1]);
    int steps = 0;
    for (;;){
        while (st[0] == PDDL_SEARCH_CONT && steps < CMP_MAX_STEPS){
            st[0] = pddlSearchStep(s[0], &C.err);
            st[1] = pddlSearchStep(s[1], &C.err);
            assert(st[0] == st[1]);
            ++steps;
        }
        if (st[0] != PDDL_SEARCH_FOUND)
            break;

        int cost = assertPlansEq(s, c->cfg.fdr);
        if (!c->anytime || steps >= CMP_MAX_STEPS)
            break;

        pddl_num_t bound;
        pddlNumSetIntDelta(&bound, cost, -1);
        pddlSearchSetPlanCostUpperBound(s[0], &bound);
        pddlSearchSetPlanCostUpperBound(s[1], &bound);
        st[0] = pddlSearchStep(s[0], &C.err);
        st[1] = pddlSearchStep(s[1], &C.err);
        assert(st[0] == st[1]);
        ++steps;
    }
    if (st[0] == PDDL_SEARCH_ERR){
        assert(pddlErrIsSet(&C.err));
        pddlErrClear(&C.err);
    }

    pddl_search_stat_t stat[2];
    pddlSearchStat(s[0], stat + 0);
    pddlSearchStat(s[1], stat + 1);
    assertStatEq(stat + 0, stat + 1);
    assertDumpEq(s[0], s[1]);

    for (int k = 0; k < 2; ++k){
        pddlSearchDel(s[k]);
        for (int i = 0; i < 1 + c->tb_heur_size; ++i){
            if (heur[k][i] != NULL)
                pddlHeurDel(heur[k][i]);
        }
    }
}

/** Compares ALG with the heuristic HEUR and the weight H_WEIGHT */
static void cmpAlg(pddl_search_alg_t alg, cmp_heur_new_fn heur, int h_weight)
{
    cmp_t c;
    cmpInit(&c, alg, heur);
    c.cfg.h_weight = h_weight;
    cmpRun(&c);
}

/* Blind A* (no heuristic object) */
TEST(search_cmp_blind_noheur, search)
{
    cmpAlg(PDDL_SEARCH_ASTAR, NULL, 1);
}

/* A* with the blind heuristic */
TEST(search_cmp_blind, search)
{
    cmpAlg(PDDL_SEARCH_ASTAR, heurBlind, 1);
}

/* A* with h^max */
TEST(search_cmp_astar_hmax, search)
{
    cmpAlg(PDDL_SEARCH_ASTAR, heurHMax, 1);
}

/* A* with LM-cut */
TEST(search_cmp_astar_lmc, search)
{
    cmpAlg(PDDL_SEARCH_ASTAR, heurLMCut, 1);
}

/* Weighted A* with FF and the weight 2 */
TEST(search_cmp_wastar_ff, search)
{
    cmpAlg(PDDL_SEARCH_WEIGHTED_ASTAR, heurFF, 2);
}

/* Weighted A* with LM-cut and the weight 1 */
TEST(search_cmp_wastar_lmc_w1, search)
{
    cmpAlg(PDDL_SEARCH_WEIGHTED_ASTAR, heurLMCut, 1);
}

/* A* with LM-cut generating successors in the order of the successor
 * generator */
TEST(search_cmp_astar_lmc_succ_gen_tree_order, search)
{
    cmp_t c;
    cmpInit(&c, PDDL_SEARCH_ASTAR, heurLMCut);
    c.cfg.succ_gen_tree_order = pddl_true;
    cmpRun(&c);
}

/* A* with LM-cut and the state packer LAYOUT */
static void cmpPacker(pddl_fdr_state_packer_layout_t layout, float time_limit)
{
    cmp_t c;
    cmpInit(&c, PDDL_SEARCH_ASTAR, heurLMCut);
    c.cfg.state_pool.packer_cfg.layout = layout;
    c.cfg.state_pool.packer_cfg.ilp_time_limit = time_limit;
    cmpRun(&c);
}

/* A* with LM-cut and the ILP state packer */
TEST_COND(search_cmp_astar_lmc_packer_ilp, search, LP)
{
    cmpPacker(PDDL_FDR_STATE_PACKER_LAYOUT_ILP, 5.f);
}

/* A* with LM-cut and the effect-affinity state packer */
TEST(search_cmp_astar_lmc_packer_eff_affinity, search)
{
    cmpPacker(PDDL_FDR_STATE_PACKER_LAYOUT_EFF_AFFINITY, 1.f);
}

/* A* with HEUR and the state pool of the type TYPE (see searchAStarPool()
 * in tests/src/search.c) */
static void cmpPool(cmp_heur_new_fn heur,
                    pddl_fdr_state_pool_type_t type,
                    int check_states,
                    float min_ratio,
                    pddl_bool_t incremental_insert)
{
    cmp_t c;
    cmpInit(&c, PDDL_SEARCH_ASTAR, heur);
    c.cfg.state_pool.type = type;
    c.cfg.state_pool.tree_min_state_size = 0;
    c.cfg.state_pool.fallback_to_ffd_array_check_states = check_states;
    c.cfg.state_pool.fallback_to_ffd_array_min_ratio = min_ratio;
    c.cfg.state_pool_incremental_insert = incremental_insert;
    cmpRun(&c);
}

/* Blind A* with the array state pool without the incremental insert */
TEST(search_cmp_blind_pool_array_no_incremental, search)
{
    cmpPool(heurBlind, PDDL_FDR_STATE_POOL_ARRAY, 1, 1.f, pddl_false);
}

/* Blind A* with the tree state pool */
TEST(search_cmp_blind_pool_tree, search)
{
    cmpPool(heurBlind, PDDL_FDR_STATE_POOL_TREE, 1, 1.f, pddl_false);
}

/* A* with LM-cut and the tree state pool */
TEST(search_cmp_astar_lmc_pool_tree, search)
{
    cmpPool(heurLMCut, PDDL_FDR_STATE_POOL_TREE, 1, 1.f, pddl_false);
}

/* Blind A* with tree-or-ffd-array switching to the array and keeping the
 * tree */
TEST(search_cmp_blind_pool_tree_or_ffd_array, search)
{
    cmpPool(heurBlind, PDDL_FDR_STATE_POOL_TREE_OR_FFD_ARRAY, 10, 1e9f,
            pddl_false);
    cmpPool(heurBlind, PDDL_FDR_STATE_POOL_TREE_OR_FFD_ARRAY, 10, 0.f,
            pddl_false);
}

/* A* with LM-cut and tree-or-ffd-array switching to the array */
TEST(search_cmp_astar_lmc_pool_tree_or_ffd_array, search)
{
    cmpPool(heurLMCut, PDDL_FDR_STATE_POOL_TREE_OR_FFD_ARRAY, 10, 1e9f,
            pddl_false);
}

/* Blind A* with the incremental insert into the tree state pool */
TEST(search_cmp_blind_pool_tree_incremental, search)
{
    cmpPool(heurBlind, PDDL_FDR_STATE_POOL_TREE, 1, 1.f, pddl_true);
}

/* A* with LM-cut and the incremental insert into the tree state pool */
TEST(search_cmp_astar_lmc_pool_tree_incremental, search)
{
    cmpPool(heurLMCut, PDDL_FDR_STATE_POOL_TREE, 1, 1.f, pddl_true);
}

/* Blind A* with the incremental insert into tree-or-ffd-array */
TEST(search_cmp_blind_pool_tree_or_ffd_array_incremental, search)
{
    cmpPool(heurBlind, PDDL_FDR_STATE_POOL_TREE_OR_FFD_ARRAY, 10, 1e9f,
            pddl_true);
    cmpPool(heurBlind, PDDL_FDR_STATE_POOL_TREE_OR_FFD_ARRAY, 10, 0.f,
            pddl_true);
}

/* Blind A* on the task with all operator costs set to INT_MAX / 2, i.e.,
 * with saturated g-values and the failure on a saturated f-value */
TEST(search_cmp_astar_saturated_cost, search)
{
    pddl_fdr_t fdr;
    pddlFDRInitCopy(&fdr, &C.fdr);
    for (int i = 0; i < fdr.op.op_size; ++i)
        fdr.op.op[i]->cost = INT_MAX / 2;
    cmp_t c;
    cmpInit(&c, PDDL_SEARCH_ASTAR, NULL);
    c.cfg.fdr = &fdr;
    cmpRun(&c);
    pddlFDRFree(&fdr);
}

/* Weighted A* with LM-cut and the weight INT_MAX, i.e., with saturated
 * f-values */
TEST(search_cmp_wastar_saturated_weight, search)
{
    cmpAlg(PDDL_SEARCH_WEIGHTED_ASTAR, heurLMCut, INT_MAX);
}

/* ALG with HEUR, the weight H_WEIGHT, and the upper bound BOUND with or
 * without stopping on f-values above it */
static void cmpBound(pddl_search_alg_t alg,
                     cmp_heur_new_fn heur,
                     int h_weight,
                     const pddl_num_t *bound,
                     pddl_bool_t f_stop)
{
    cmp_t c;
    cmpInit(&c, alg, heur);
    c.cfg.h_weight = h_weight;
    c.cfg.plan_cost_upper_bound = *bound;
    c.cfg.astar_stop_on_f_above_upper_bound = f_stop;
    cmpRun(&c);
}

/* A* with LM-cut, with and without the stop on f-values above the bound,
 * with the bound equal to the optimal cost and to the optimal cost minus
 * epsilon (or 0 if the optimal cost is not known) */
static void cmpAStarBound(pddl_bool_t f_stop)
{
    pddl_num_t bound;
    if (C.optimal_cost < 0){
        pddlNumSetInt(&bound, 0);
        cmpBound(PDDL_SEARCH_ASTAR, heurLMCut, 1, &bound, f_stop);
        return;
    }
    pddlNumSetInt(&bound, C.optimal_cost);
    cmpBound(PDDL_SEARCH_ASTAR, heurLMCut, 1, &bound, f_stop);
    pddlNumSetIntDelta(&bound, C.optimal_cost, -1);
    cmpBound(PDDL_SEARCH_ASTAR, heurLMCut, 1, &bound, f_stop);
}

/* A* with an upper bound on the plan cost (pruning by g-values only) */
TEST(search_cmp_astar_upper_bound, search)
{
    cmpAStarBound(pddl_false);
}

/* A* with an upper bound on the plan cost stopping on f-values above it */
TEST(search_cmp_astar_upper_bound_f_stop, search)
{
    cmpAStarBound(pddl_true);
}

/* Weighted A* ignores the stop on f-values above the upper bound */
TEST(search_cmp_wastar_upper_bound_no_f_stop, search)
{
    if (C.optimal_cost < 0)
        return;
    pddl_num_t bound;
    pddlNumSetInt(&bound, C.optimal_cost);
    cmpBound(PDDL_SEARCH_WEIGHTED_ASTAR, heurFF, 2, &bound, pddl_true);
}

/* Anytime A* with LM-cut, and anytime weighted A* with FF (which may find
 * more than one plan) */
TEST(search_cmp_anytime, search)
{
    cmp_t c;
    cmpInit(&c, PDDL_SEARCH_ASTAR, heurLMCut);
    c.anytime = pddl_true;
    cmpRun(&c);

    cmpInit(&c, PDDL_SEARCH_WEIGHTED_ASTAR, heurFF);
    c.cfg.h_weight = 5;
    c.anytime = pddl_true;
    cmpRun(&c);
}

/* A* with LM-cut and the tie-breaking heuristics FF and goal-count */
TEST(search_cmp_astar_lmc_tb_ff_gc, search)
{
    cmp_t c;
    cmpInit(&c, PDDL_SEARCH_ASTAR, heurLMCut);
    c.tb_heur[0] = heurFF;
    c.tb_heur[1] = heurGoalCount;
    c.tb_heur_size = 2;
    cmpRun(&c);
}

/* Blind A* with the tie-breaking heuristic LM-cut, and weighted A* with FF
 * and the tie-breaking heuristic h^max */
TEST(search_cmp_tb, search)
{
    cmp_t c;
    cmpInit(&c, PDDL_SEARCH_ASTAR, NULL);
    c.tb_heur[0] = heurLMCut;
    c.tb_heur_size = 1;
    cmpRun(&c);

    cmpInit(&c, PDDL_SEARCH_WEIGHTED_ASTAR, heurFF);
    c.cfg.h_weight = 3;
    c.tb_heur[0] = heurHMax;
    c.tb_heur_size = 1;
    cmpRun(&c);
}

/* Tie-breaking heuristics reporting dead ends: the dead-end heuristic as
 * the first and as the last tie-breaker, and h^max (dead ends on
 * unsolvable tasks) as a tie-breaker of blind A* */
TEST(search_cmp_tb_dead_end, search)
{
    cmp_t c;
    cmpInit(&c, PDDL_SEARCH_ASTAR, heurLMCut);
    c.tb_heur[0] = heurDeadEnd;
    c.tb_heur[1] = heurFF;
    c.tb_heur_size = 2;
    cmpRun(&c);

    cmpInit(&c, PDDL_SEARCH_ASTAR, heurDeadEnd);
    c.tb_heur[0] = heurFF;
    c.tb_heur[1] = heurDeadEnd;
    c.tb_heur_size = 2;
    cmpRun(&c);

    cmpInit(&c, PDDL_SEARCH_ASTAR, NULL);
    c.tb_heur[0] = heurGoalCount;
    c.tb_heur[1] = heurHMax;
    c.tb_heur_size = 2;
    cmpRun(&c);
}

static pddl_heur_t *heurAdd(void)
{
    return pddlHeurHAdd(&C.fdr, &C.err);
}

/* The greedy search ALG with HEUR, with or without re-opening, the
 * generation of successors in the order of the successor generator, and
 * the anytime mode */
static void cmpGreedy(pddl_search_alg_t alg, cmp_heur_new_fn heur,
                      pddl_bool_t reopen, pddl_bool_t tree_order,
                      pddl_bool_t anytime)
{
    cmp_t c;
    cmpInit(&c, alg, heur);
    c.cfg.greedy_reopen_closed_states = reopen;
    c.cfg.succ_gen_tree_order = tree_order;
    c.anytime = anytime;
    cmpRun(&c);
}

/* GBFS, see cmpGreedy() */
static void cmpGBFS(cmp_heur_new_fn heur, pddl_bool_t reopen,
                    pddl_bool_t tree_order, pddl_bool_t anytime)
{
    cmpGreedy(PDDL_SEARCH_GBFS, heur, reopen, tree_order, anytime);
}

/* GBFS with FF */
TEST(search_cmp_gbfs_ff, search)
{
    cmpGBFS(heurFF, pddl_false, pddl_false, pddl_false);
}

/* GBFS with h^add */
TEST(search_cmp_gbfs_add, search)
{
    cmpGBFS(heurAdd, pddl_false, pddl_false, pddl_false);
}

/* GBFS with FF generating successors in the order of the successor
 * generator */
TEST(search_cmp_gbfs_ff_succ_gen_tree_order, search)
{
    cmpGBFS(heurFF, pddl_false, pddl_true, pddl_false);
}

/* GBFS with FF and re-opening of closed states */
TEST(search_cmp_gbfs_ff_reopen, search)
{
    cmpGBFS(heurFF, pddl_true, pddl_false, pddl_false);
}

/* Blind GBFS (no heuristic object), with and without re-opening */
TEST(search_cmp_gbfs_blind, search)
{
    cmpGBFS(NULL, pddl_false, pddl_false, pddl_false);
    cmpGBFS(NULL, pddl_true, pddl_false, pddl_false);
}

/* GBFS with FF on the task with all operator costs set to INT_MAX / 2,
 * i.e., with saturated g-values */
TEST(search_cmp_gbfs_saturated_cost, search)
{
    pddl_fdr_t fdr;
    pddlFDRInitCopy(&fdr, &C.fdr);
    for (int i = 0; i < fdr.op.op_size; ++i)
        fdr.op.op[i]->cost = INT_MAX / 2;
    cmp_t c;
    cmpInit(&c, PDDL_SEARCH_GBFS, heurFF);
    c.cfg.fdr = &fdr;
    cmpRun(&c);
    pddlFDRFree(&fdr);
}

/* GBFS with FF and the optimal cost as the upper bound on the plan cost,
 * with and without re-opening */
TEST(search_cmp_gbfs_upper_bound, search)
{
    if (C.optimal_cost < 0)
        return;
    for (int reopen = 0; reopen < 2; ++reopen){
        cmp_t c;
        cmpInit(&c, PDDL_SEARCH_GBFS, heurFF);
        c.cfg.greedy_reopen_closed_states = reopen;
        pddlNumSetInt(&c.cfg.plan_cost_upper_bound, C.optimal_cost);
        cmpRun(&c);
    }
}

/* Anytime GBFS with FF: the expansions interrupted by found goals are
 * finished in the same way */
TEST(search_cmp_anytime_gbfs_ff, search)
{
    cmpGBFS(heurFF, pddl_false, pddl_false, pddl_true);
}

/* Anytime GBFS with FF and re-opening */
TEST(search_cmp_anytime_gbfs_ff_reopen, search)
{
    cmpGBFS(heurFF, pddl_true, pddl_false, pddl_true);
}

/* Anytime blind GBFS with re-opening (many interrupted expansions) */
TEST(search_cmp_anytime_gbfs_blind_reopen, search)
{
    cmpGBFS(NULL, pddl_true, pddl_false, pddl_true);
}

/* GBFS with FF and the tie-breaking heuristic goal-count, with and without
 * re-opening, and with dead-end tie-breakers */
TEST(search_cmp_gbfs_tb, search)
{
    for (int reopen = 0; reopen < 2; ++reopen){
        cmp_t c;
        cmpInit(&c, PDDL_SEARCH_GBFS, heurFF);
        c.cfg.greedy_reopen_closed_states = reopen;
        c.tb_heur[0] = heurGoalCount;
        c.tb_heur_size = 1;
        cmpRun(&c);
    }

    cmp_t c;
    cmpInit(&c, PDDL_SEARCH_GBFS, heurFF);
    c.tb_heur[0] = heurGoalCount;
    c.tb_heur[1] = heurHMax;
    c.tb_heur_size = 2;
    cmpRun(&c);

    cmpInit(&c, PDDL_SEARCH_GBFS, NULL);
    c.tb_heur[0] = heurDeadEnd;
    c.tb_heur_size = 1;
    cmpRun(&c);
}

/* Lazy GBFS, see cmpGreedy() */
static void cmpLazy(cmp_heur_new_fn heur, pddl_bool_t reopen,
                    pddl_bool_t tree_order, pddl_bool_t anytime)
{
    cmpGreedy(PDDL_SEARCH_LAZY, heur, reopen, tree_order, anytime);
}

/* Lazy GBFS with FF */
TEST(search_cmp_lazy_ff, search)
{
    cmpLazy(heurFF, pddl_false, pddl_false, pddl_false);
}

/* Lazy GBFS with h^add */
TEST(search_cmp_lazy_add, search)
{
    cmpLazy(heurAdd, pddl_false, pddl_false, pddl_false);
}

/* Lazy GBFS with FF generating successors in the order of the successor
 * generator */
TEST(search_cmp_lazy_ff_succ_gen_tree_order, search)
{
    cmpLazy(heurFF, pddl_false, pddl_true, pddl_false);
}

/* Lazy GBFS with FF and re-opening of closed states (including states
 * closed as dead ends on expansion) */
TEST(search_cmp_lazy_ff_reopen, search)
{
    cmpLazy(heurFF, pddl_true, pddl_false, pddl_false);
}

/* Lazy GBFS with h^max, with and without re-opening: dead ends detected on
 * expansion on the tasks with dead ends */
TEST(search_cmp_lazy_hmax, search)
{
    cmpLazy(heurHMax, pddl_false, pddl_false, pddl_false);
    cmpLazy(heurHMax, pddl_true, pddl_false, pddl_false);
}

/* Blind lazy GBFS (no heuristic object), with and without re-opening */
TEST(search_cmp_lazy_blind, search)
{
    cmpLazy(NULL, pddl_false, pddl_false, pddl_false);
    cmpLazy(NULL, pddl_true, pddl_false, pddl_false);
}

/* Lazy GBFS with FF on the task with all operator costs set to
 * INT_MAX / 2, i.e., with saturated g-values */
TEST(search_cmp_lazy_saturated_cost, search)
{
    pddl_fdr_t fdr;
    pddlFDRInitCopy(&fdr, &C.fdr);
    for (int i = 0; i < fdr.op.op_size; ++i)
        fdr.op.op[i]->cost = INT_MAX / 2;
    cmp_t c;
    cmpInit(&c, PDDL_SEARCH_LAZY, heurFF);
    c.cfg.fdr = &fdr;
    cmpRun(&c);
    pddlFDRFree(&fdr);
}

/* Lazy GBFS with FF and the optimal cost as the upper bound on the plan
 * cost, with and without re-opening */
TEST(search_cmp_lazy_upper_bound, search)
{
    if (C.optimal_cost < 0)
        return;
    for (int reopen = 0; reopen < 2; ++reopen){
        cmp_t c;
        cmpInit(&c, PDDL_SEARCH_LAZY, heurFF);
        c.cfg.greedy_reopen_closed_states = reopen;
        pddlNumSetInt(&c.cfg.plan_cost_upper_bound, C.optimal_cost);
        cmpRun(&c);
    }
}

/* Anytime lazy GBFS with FF: the expansions interrupted by found goals are
 * finished in the same way (with the h-values of the expanded state) */
TEST(search_cmp_anytime_lazy_ff, search)
{
    cmpLazy(heurFF, pddl_false, pddl_false, pddl_true);
}

/* Anytime lazy GBFS with FF and re-opening */
TEST(search_cmp_anytime_lazy_ff_reopen, search)
{
    cmpLazy(heurFF, pddl_true, pddl_false, pddl_true);
}

/* Anytime blind lazy GBFS with re-opening, and anytime lazy GBFS with h^max
 * and re-opening (dead ends) */
TEST(search_cmp_anytime_lazy_reopen, search)
{
    cmpLazy(NULL, pddl_true, pddl_false, pddl_true);
    cmpLazy(heurHMax, pddl_true, pddl_false, pddl_true);
}

/* Lazy GBFS with FF and the tie-breaking heuristic goal-count, with and
 * without re-opening, and with dead-end tie-breakers */
TEST(search_cmp_lazy_tb, search)
{
    for (int reopen = 0; reopen < 2; ++reopen){
        cmp_t c;
        cmpInit(&c, PDDL_SEARCH_LAZY, heurFF);
        c.cfg.greedy_reopen_closed_states = reopen;
        c.tb_heur[0] = heurGoalCount;
        c.tb_heur_size = 1;
        cmpRun(&c);
    }

    cmp_t c;
    cmpInit(&c, PDDL_SEARCH_LAZY, heurFF);
    c.cfg.greedy_reopen_closed_states = pddl_true;
    c.tb_heur[0] = heurGoalCount;
    c.tb_heur[1] = heurHMax;
    c.tb_heur_size = 2;
    cmpRun(&c);

    cmpInit(&c, PDDL_SEARCH_LAZY, NULL);
    c.tb_heur[0] = heurDeadEnd;
    c.tb_heur_size = 1;
    cmpRun(&c);
}
